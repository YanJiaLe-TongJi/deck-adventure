"""One trusted-LAN room per listener. Frames are a big-endian size and UTF-8 JSON."""

from copy import deepcopy
import ipaddress
import json
import os
import re
import secrets
import socket
import socketserver
import struct
import threading
import time

from coop.server.room import CODE_ALPHABET, MAX_FRAME, Fault, Room, integer, player_name, text
from .plays import PlayQueue


VERSION = 4  # Host and native clients must agree on mountain events, enemy stats and intent damage.
_REQUEST = 4096
_RESPONSE = MAX_FRAME + _REQUEST
_NETWORKS = tuple(ipaddress.IPv4Network(cidr) for cidr in (
    "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "169.254.0.0/16",
    "100.64.0.0/10", "127.0.0.0/8",
))


def local_ip(ip):
    try:
        address = ipaddress.IPv4Address(ip)
    except ValueError:
        return False
    return any(address in network for network in _NETWORKS)


def _endpoint(ip, port, hosting=False):
    if isinstance(ip, str) and local_ip(ip):
        return ip, integer(port, 0 if hosting else 1, 65535, "端口")
    raise Fault(400, "bad_address", "请使用局域网 IPv4 地址")


def _encode(payload, limit):
    try:
        raw = json.dumps(payload, ensure_ascii=False, allow_nan=False, separators=(",", ":")).encode()
    except (ValueError, TypeError, RecursionError) as exc:
        raise Fault(400, "bad_frame", "无法编码联机消息") from exc
    if len(raw) > limit:
        raise Fault(413, "too_large", "联机消息过长")
    return struct.pack("!I", len(raw)) + raw


def _receive(sock, limit, timeout):
    deadline = time.monotonic() + timeout

    def read(size):
        buf = bytearray()
        while len(buf) < size:
            left = deadline - time.monotonic()
            if left <= 0:
                raise TimeoutError("联机消息超时")
            sock.settimeout(left)
            data = sock.recv(size - len(buf))
            if not data:
                raise ConnectionError("对方已断开连接")
            buf.extend(data)
        return buf

    size, = struct.unpack("!I", read(4))
    if size > limit:
        raise Fault(413, "too_large", "联机消息过长")
    try:
        packet = json.loads(read(size).decode("utf-8"))
    except (ValueError, RecursionError):
        packet = None
    if not isinstance(packet, dict):
        raise Fault(400, "bad_frame", "无效的联机消息")
    if type(packet.get("version")) is not int or packet["version"] != VERSION:
        raise Fault(409, "version_mismatch", "联机协议不一致，请所有玩家使用同一版客户端")
    return packet


class _LanRoom(Room):
    """Seat zero belongs to the local process, even if its UI stops polling."""

    def __init__(self, name, argv):
        code = "".join(secrets.choice(CODE_ALPHABET) for _ in range(6))
        super().__init__(code, player_name({"name": name}), "", argv, time.monotonic())
        self.guests = {}
        self.ending = False
        self.plays = PlayQueue()

    def state(self, seat):
        result = super().state(seat)
        if result["game"] is not None:
            # The UI may retain an old frame. Leave the engine's raw views
            # intact for the worker's exact replay comparison after a restart.
            result["game"] = deepcopy(result["game"])
            self.plays.publish(result["game"])
        return result

    def _run(self, line):
        # Room._act has authenticated the seat, validated and canonicalized
        # every field and filtered retries. It commits seq only if we succeed.
        if line.startswith("act "):
            _, seat, kind, index, target, ally, ticket = line.split()
            if kind == "play":
                self.plays.enqueue(self.views[int(seat)], int(index), int(target),
                                   int(ally), int(ticket), self.touched)
                self.revision += 1
                return
            if self.plays.pending:
                raise Fault(409, "queue_busy", "请等待队列里的牌结算完毕后再操作。")
        super()._run(line)

    def refresh(self, now):
        self.touched = self.seats[0].last_seen = now
        super().refresh(now)
        active = {s.token for s in self.seats[1:]}
        self.guests = {key: token for key, token in self.guests.items() if token in active}
        if self.closed or self.ending or not self.plays.pending or now < self.plays.due:
            return
        # A late poll still settles only one play. The next deadline starts
        # from this result, so concurrent polls cannot consume a whole burst.
        play = self.plays.pending[0]
        reason = ""
        try:
            super()._run(play.checked_command(self.views[play.seat]))
        except Fault as exc:
            reason = str(exc) or "规则程序未能结算这张牌。"
            self.revision += 1  # No successful Room._run to advance it for us.
        self.plays.finish(self.views[play.seat], max(now, time.monotonic()), reason)

    def remote(self, packet):
        code = packet.get("code")
        if not isinstance(code, str) or not code.isascii() or not secrets.compare_digest(code, self.code):
            raise Fault(404, "room_not_found", "房间码不正确或房间已解散")
        op, data, key = packet.get("op"), packet.get("data"), packet.get("key")
        if op in ("start", "auto"):
            raise Fault(403, "host_required", "仅房主可执行此操作")
        if op not in ("join", "state", "act", "leave"):
            raise Fault(404, "not_found", "没有该接口")
        if not isinstance(data, dict) or not isinstance(key, str) or not re.fullmatch("[0-9a-f]{64}", key):
            raise Fault(400, "bad_request", "无效的联机请求")

        with self.lock:
            if self.ending:
                raise Fault(410, "room_closed", "房主已解散房间，本局结束。")
            now = time.monotonic()
            self.refresh(now)
            # Only guest keys can select a seat. Ignore all caller-supplied room
            # tokens, including seat zero's. Repeating a lost join is safe.
            token = self.guests.get(key)
            if op == "join":
                if token is None:
                    result = self.dispatch("join", {"name": data.get("name")}, now)
                    self.guests[key] = result["token"]
                    return result
                op = "state"
                data = {}
            result = self.dispatch(op, dict(data, token=token), now)
            if op == "leave":
                self.guests.pop(key, None)
            return result


class _Handler(socketserver.BaseRequestHandler):
    def handle(self):
        sock = self.request
        timeout = 4
        try:
            while True:
                try:
                    packet = _receive(sock, _REQUEST, timeout)
                    result = self.server.room.remote(packet)
                    reply = _encode(dict(result, version=VERSION), _RESPONSE)
                except Fault as exc:
                    sock.settimeout(2)
                    sock.sendall(_encode(dict(exc.payload, status=exc.status, version=VERSION), _RESPONSE))
                    return
                sock.settimeout(4)
                sock.sendall(reply)
                if packet["op"] == "leave":
                    return
                timeout = 20
        except OSError:
            # A dropped socket is not a departure. Keep its seat for the next poll.
            return


class _Listener(socketserver.ThreadingTCPServer):
    allow_reuse_address = os.name != "nt"

    def __init__(self, address, room):
        self.room = room
        self.clients = set()
        self.lock = threading.Lock()
        super().__init__(address, _Handler)

    def server_bind(self):
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()

    def verify_request(self, request, client_address):
        with self.lock:
            if len(self.clients) >= 12 or not local_ip(client_address[0]):
                return False
            self.clients.add(request)
            return True

    def shutdown_request(self, request):
        with self.lock:
            self.clients.discard(request)
        super().shutdown_request(request)

    def stop(self):
        self.shutdown()
        with self.lock:
            for sock in self.clients:
                try:
                    sock.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
                sock.close()  # On Windows shutdown alone need not wake a timed recv.
        self.server_close()  # Join handlers before closing the C++ child.


class Host:
    """The local player uses the room directly. No TCP request has owner rights."""

    def __init__(self, bind, port, name, engine):
        argv = list(engine) if isinstance(engine, (tuple, list)) else [os.fspath(engine)]
        self._room = _LanRoom(name, argv)
        self.code = self._room.code
        self._server = _Listener(_endpoint(bind, port, hosting=True), self._room)
        self.address, self.port = self._server.server_address
        self._shutdown = threading.Lock()
        self._thread = threading.Thread(target=self._server.serve_forever, args=(0.05,), daemon=True)
        self._thread.start()

    def call(self, op, data=None):
        if op == "leave":
            self.close()
            return dict(ok=True, left=True, code=self.code, started=self._room.views is not None)
        if op not in ("state", "act", "start", "auto"):
            raise Fault(404, "not_found", "没有该接口")
        room = self._room
        with room.lock:
            return room.dispatch(op, dict(data or {}, token=room.seats[0].token), time.monotonic())

    def close(self, notify=False):
        with self._shutdown:
            if not self._room.closed:
                with self._room.lock:
                    self._room.ending = True
                    active = any(s.online for s in self._room.seats[1:])
                if notify and active:
                    # Leave time for the next 240 ms state poll to receive "room_closed".
                    time.sleep(.6)
                self._server.stop()
                self._thread.join()
                with self._room.lock:
                    self._room.close()


class Guest:
    """Keep one connection and one seat secret across reconnects, never a local game."""

    def __init__(self, address, port, code, name):
        self.address, self.port = _endpoint(address, port)
        self.code = text(code, 16, "房间码").strip().upper()
        self._key = secrets.token_hex(32)
        self._lock = threading.Lock()
        self._sock = None
        self._closed = False
        self._exchange("join", {"name": player_name({"name": name})})

    def _disconnect(self):
        if self._sock is not None:
            self._sock.close()
            self._sock = None

    def _exchange(self, op, data):
        frame = _encode(dict(version=VERSION, code=self.code, key=self._key, op=op, data=data), _REQUEST)
        for attempt in range(2):
            if self._sock is None:
                self._sock = socket.create_connection((self.address, self.port), 1 if op == "leave" else 3)
            try:
                self._sock.settimeout(2)
                self._sock.sendall(frame)
                reply = _receive(self._sock, _RESPONSE, 1 if op == "leave" else 5)
                reply.pop("version")
                if reply.get("ok") is True:
                    return reply
                if (reply.get("ok") is not False or type(reply.get("status")) is not int
                        or not isinstance(reply.get("reason"), str) or not isinstance(reply.get("error"), str)):
                    raise ConnectionError("房主返回了无效消息")
                details = {"nextSeq": reply["nextSeq"]} if type(reply.get("nextSeq")) is int else {}
                raise Fault(reply["status"], reply["reason"], reply["error"], **details)
            except Fault as exc:
                if exc.payload["reason"] == "room_closed":
                    self._closed = True
                self._disconnect()
                raise
            except OSError:
                self._disconnect()
                if attempt:
                    raise
                # Reuse the exact key, seq and ticket if the first reply got lost.

    def call(self, op, data=None):
        with self._lock:
            if self._closed:
                raise ConnectionError("已离开房间")
            if op == "leave":
                self._closed = True
                try:
                    return self._exchange(op, {})
                finally:
                    self._disconnect()
            return self._exchange(op, data or {})

    def close(self):
        try:
            self.call("leave")
        except (OSError, Fault):
            pass
