"""Co-op room HTTP gateway and static client. Python 3.9+, standard library only."""

import argparse
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
import json
import logging
from pathlib import Path
import re
import shutil
import socket
import ssl
import sys
import threading
import time
from urllib.parse import unquote, urlsplit

if __package__:
    from .room import Fault, Rooms
else:
    from room import Fault, Rooms

COOP = (Path(sys.executable).resolve().parent if getattr(sys, "frozen", False)
        else Path(__file__).resolve().parents[1])
ENGINE = COOP / ("deck_coop_engine.exe" if sys.platform == "win32" else "deck_coop_engine")
WEB = COOP / "web"
# Prefer bundled assets for portable copies. A source checkout can use the originals.
ART = {
    **{f"art/map{n}.png": f"art/hd2d/HD2D_Ch{n}_DioramaMap.png" for n in range(1, 4)},
    "art/field.png": "scene/chapter1/Assets/chapter1_battlefield.png",
    "art/player.png": "scene/chapter1/Assets/battle_traveler.png",
    "art/goblin.png": "scene/chapter1/Assets/battle_goblin.png",
    "art/cards.png": "assets/adventure/cards.png",
    "art/chime.wav": "assets/menu/select.wav",
}
MIME = {
    ".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8",
    ".js": "text/javascript; charset=utf-8", ".svg": "image/svg+xml",
    ".png": "image/png", ".webp": "image/webp", ".jpg": "image/jpeg",
    ".wav": "audio/wav", ".woff": "font/woff", ".woff2": "font/woff2",
    ".ico": "image/x-icon", ".json": "application/json",
}
OPS = {"create", "join", "start", "state", "act", "auto", "leave"}
MAX_BODY = 4096


def static_path(web, raw):
    """Only published files from web or the eight explicitly named assets."""
    try:
        path = unquote(raw.partition("?")[0], errors="strict")
    except UnicodeError:
        return None
    if not re.fullmatch(r"/(?:[A-Za-z0-9_-][A-Za-z0-9._-]*/)*[A-Za-z0-9_.-]*", path):
        return None
    key = "index.html" if path == "/" else path[1:]
    if not key or any(comp.startswith(".") or comp.endswith(".") for comp in key.split("/")):
        return None
    if Path(key).suffix.lower() not in MIME:
        return None
    try:
        file = (web / key).resolve()
        if not file.is_relative_to(web):
            return None
        if not file.is_file() and key in ART:
            repo = web.parents[1]
            file = (repo / ART[key]).resolve()
            if not file.is_relative_to(repo):
                return None
        return file if file.is_file() else None
    except (OSError, RuntimeError, ValueError):
        return None


def origin(value):
    u = urlsplit(value)
    if (u.scheme not in ("http", "https") or u.username is not None
            or u.password is not None or not u.hostname or u.path not in ("", "/")
            or u.query or u.fragment or not re.fullmatch(r"[a-zA-Z0-9.:\[\]_-]+", u.netloc)):
        raise ValueError("expected scheme://host[:port]")
    return u.scheme, u.hostname.lower(), u.port or (443 if u.scheme == "https" else 80)


class Handler(BaseHTTPRequestHandler):
    server_version = "DeckCoop"
    sys_version = ""

    def log_message(self, *args):
        # Do not log path, query, headers, room codes, tokens, or action bodies.
        pass

    def _headers(self, status, kind, length, cache="no-store"):
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(length))
        self.send_header("Cache-Control", cache)
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; "
                         "object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'")
        self.send_header("Connection", "close")
        self.end_headers()
        self.close_connection = True

    def _json(self, status, payload):
        data = json.dumps(payload, ensure_ascii=False, allow_nan=False, separators=(",", ":")).encode()
        self._headers(status, "application/json; charset=utf-8", len(data))
        if self.command != "HEAD":
            self.wfile.write(data)

    def _same_origin(self):
        hosts = self.headers.get_all("Host", [])
        origins = self.headers.get_all("Origin", [])
        if len(hosts) != 1 or len(origins) > 1:
            return False
        try:
            direct = origin(("https://" if self.server.tls else "http://") + hosts[0])
            expected = self.server.public_origin or direct
            if self.server.local and not self.server.public_origin:
                if direct[1] not in ("localhost", "127.0.0.1", "::1", self.server.server_address[0]):
                    return False
            if origins and origin(origins[0]) != expected:
                return False
        except ValueError:
            return False
        return self.headers.get("Sec-Fetch-Site", "same-origin") in ("same-origin", "none")

    def _read(self):
        if not self._same_origin():
            raise Fault(403, "origin", "请从房间服务器的同源网址进入")
        if (self.headers.get_content_type() != "application/json"
                or self.headers.get("Transfer-Encoding") or self.headers.get("Content-Encoding")):
            raise Fault(415, "json_only", "请发送 JSON 请求")
        raw = self.headers.get_all("Content-Length", [])
        if len(raw) != 1 or not re.fullmatch(r"[0-9]{1,8}", raw[0]):
            raise Fault(400, "bad_request", "请求长度无效")
        length = int(raw[0])
        if length > MAX_BODY:
            raise Fault(413, "too_large", "请求过大")
        packet = self.rfile.read(length)
        if len(packet) != length:
            raise Fault(400, "bad_request", "请求未完整接收")
        try:
            data = json.loads(packet.decode("utf8"))
        except (ValueError, RecursionError):
            raise Fault(400, "bad_json", "请求内容格式有误")
        if not isinstance(data, dict):
            raise Fault(400, "bad_json", "请求必须是一个对象")
        auth = self.headers.get("Authorization")
        if auth:
            if not auth.startswith("Bearer ") or "token" in data:
                raise Fault(401, "invalid_token", "请使用一个有效的座位凭证")
            data["token"] = auth[7:]
        return data

    def do_POST(self):
        try:
            op = self.path[5:] if self.path.startswith("/api/") else None
            if op not in OPS:
                raise Fault(404, "not_found", "没有该接口")
            self.server.rate(self.client_address[0], op)
            result = self.server.rooms.call(op, self._read())
            self._json(200, result)
        except Fault as err:
            self._json(err.status, err.payload)
        except (OSError, TimeoutError):
            # The caller may have left after the engine committed. A retry uses its old seq.
            self.close_connection = True
        except Exception:
            logging.exception("Unexpected room gateway error")
            self._json(500, dict(ok=False, reason="internal", error="房间请求处理失败"))

    def do_GET(self):
        file = static_path(self.server.web, self.path)
        if file is None:
            return self._json(404, dict(ok=False, reason="not_found", error="资源不存在"))
        kind = MIME[file.suffix.lower()]
        cache = "no-cache" if file.suffix in (".html", ".css", ".js") else "public, max-age=3600"
        with file.open("rb") as stream:
            self._headers(200, kind, file.stat().st_size, cache)
            if self.command != "HEAD":
                shutil.copyfileobj(stream, self.wfile)

    do_HEAD = do_GET


class Server(ThreadingHTTPServer):
    request_queue_size = 96
    # SO_REUSEADDR allows another listener on the exact same Windows endpoint.
    # Two processes would each see a different set of rooms after a double launch.
    allow_reuse_address = sys.platform != "win32"
    # Wait briefly for in-flight commands on shutdown, so room cleanup cannot race a late start.
    daemon_threads = False

    def __init__(self, address, rooms, web=WEB, tls=None, public_origin=None):
        self.rooms = rooms
        self.web = Path(web).resolve()
        self.tls = tls
        self.public_origin = public_origin
        self.capacity = threading.BoundedSemaphore(96)
        self.limits = {}
        self.limit_lock = threading.Lock()
        self.next_sweep = time.monotonic() + 5
        if ":" in address[0]:
            self.address_family = socket.AF_INET6
        super().__init__(address, Handler)
        self.local = ipaddress.ip_address(self.server_address[0]).is_loopback

    def server_bind(self):
        if sys.platform == "win32":
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()

    def rate(self, ip, op):
        # In addition to the connection cap, limit expensive room/password operations.
        auth = op in ("create", "join")
        now = time.monotonic()
        with self.limit_lock:
            bucket = self.limits.setdefault((ip, auth), deque())
            cutoff = now - (10 if auth else 1)
            while bucket and bucket[0] < cutoff:
                bucket.popleft()
            if len(bucket) >= (32 if auth else 480):
                raise Fault(429, "rate_limited", "请求过于频繁，请稍后再试")
            bucket.append(now)

    def process_request(self, request, client_address):
        if not self.capacity.acquire(blocking=False):
            self.shutdown_request(request)
            return
        try:
            super().process_request(request, client_address)
        except Exception:
            self.capacity.release()
            raise

    def process_request_thread(self, request, client_address):
        try:
            request.settimeout(8)
            if self.tls:
                request = self.tls.wrap_socket(request, server_side=True)
            super().process_request_thread(request, client_address)
        except OSError:
            self.shutdown_request(request)
        finally:
            self.capacity.release()

    def handle_error(self, request, client_address):
        if not isinstance(sys.exc_info()[1], OSError):
            logging.exception("Request handling failed")

    def service_actions(self):
        now = time.monotonic()
        if now >= self.next_sweep:
            self.next_sweep = now + 5
            with self.limit_lock:
                self.limits = {key: q for key, q in self.limits.items() if q and q[-1] >= now - 10}
            self.rooms.sweep()

    def server_close(self):
        super().server_close()
        self.rooms.close()


def main():
    parser = argparse.ArgumentParser(description="卡组构筑冒险 · 联机房间")
    parser.add_argument("--bind", default="127.0.0.1", help="监听地址")
    parser.add_argument("--port", type=int, default=8765, help="HTTP(S) 端口")
    parser.add_argument("--engine", type=Path, default=ENGINE, help="C++ 联机程序")
    parser.add_argument("--web", type=Path, default=WEB, help="联机前端目录")
    parser.add_argument("--max-rooms", type=int, default=64)
    parser.add_argument("--origin", help="反向代理对外的完整来源，如 https://play.example.org")
    parser.add_argument("--cert", type=Path, help="TLS 证书链 PEM")
    parser.add_argument("--key", type=Path, help="TLS 私钥 PEM")
    args = parser.parse_args()
    if not 0 <= args.port <= 65535 or not 1 <= args.max_rooms <= 4096:
        parser.error("端口号或房间数量无效")
    if not args.engine.is_file():
        parser.error(f"找不到联机规则程序 {args.engine}")
    if not (args.web / "index.html").is_file():
        parser.error(f"找不到联机客户端 {args.web / 'index.html'}")
    tls = None
    if bool(args.cert) != bool(args.key):
        parser.error("请同时提供 --cert 与 --key")
    if args.cert:
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.minimum_version = ssl.TLSVersion.TLSv1_2
        tls.load_cert_chain(str(args.cert), str(args.key))
    try:
        public = origin(args.origin) if args.origin else None
    except ValueError:
        parser.error("--origin 应填写完整的来源域名和协议")
    rooms = Rooms([str(args.engine.resolve())], args.max_rooms)
    with Server((args.bind, args.port), rooms, args.web, tls, public) as server:
        if not server.local and not tls and not public:
            logging.warning("公网请使用 HTTPS 反向代理或 TLS 证书，避免明文传输口令与座位凭证")
        host = f"[{args.bind}]" if ":" in args.bind else args.bind
        print(f"Deck Co-op  {'https' if tls else 'http'}://{host}:{server.server_port}/", flush=True)
        if public:
            print(f"Public origin  {args.origin}", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
