"""Co-op sessions. Each room has a single writer and a private C++ rules process."""

from dataclasses import dataclass, field
import hashlib
import json
import queue
import re
import secrets
import subprocess
import threading
import time
import unicodedata

CODE_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
COMMANDS = {"move", "interact", "choice", "play", "end", "potion"}
HEARTBEAT = 15
LOBBY_GRACE = 120
IDLE_TTL = 1800
MAX_FRAME = 4 * 1024 * 1024
MAX_U64 = (1 << 64) - 1


class Fault(Exception):
    def __init__(self, status, reason, error, **details):
        super().__init__(error)
        self.status = status
        self.payload = dict(ok=False, reason=reason, error=error, **details)


def integer(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise Fault(400, "bad_request", name + "应为范围内的整数")
    return value


def text(value, limit, name):
    if not isinstance(value, str) or len(value) > limit or any(
        unicodedata.category(c) in ("Cc", "Cs", "Cf") for c in value
    ):
        raise Fault(400, "bad_request", f"{name}最多 {limit} 个字符，不可包含控制字符")
    return value


def player_name(data):
    name = text(data.get("name"), 16, "名字").strip()
    if not name:
        raise Fault(400, "bad_request", "请填写名字")
    return name


def unsigned(value, name, limit=MAX_U64):
    if isinstance(value, str) and re.fullmatch(r"[0-9]{1,20}", value):
        value = int(value)
    return integer(value, 0, limit, name)


def command(seat, action):
    # Only this formatter can author a command. Never forward client text to stdin.
    if not isinstance(action, dict) or set(action) - {"kind", "index", "target", "ally", "ticket"}:
        raise Fault(400, "bad_action", "无法识别动作字段")
    kind = action.get("kind")
    if not isinstance(kind, str) or kind not in COMMANDS:
        raise Fault(400, "bad_action", "未知动作")
    index = integer(action.get("index", -1), -1, 65535, "索引")
    target = integer(action.get("target", -1), -1, 65535, "目标")
    ally = integer(action.get("ally", -1), -1, 3, "队友")
    stamp = unsigned(action.get("ticket"), "动作凭据", (1 << 63) - 1)
    return f"act {seat} {kind} {index} {target} {ally} {stamp}"


class Engine:
    """Bound each reply in size and time, including on Windows with blocking pipes."""

    def __init__(self, argv):
        try:
            self.child = subprocess.Popen(
                argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)
            )
        except OSError as exc:
            raise Fault(503, "engine_unavailable", "无法启动联机规则程序，请检查服务端配置") from exc
        self.replies = queue.Queue(maxsize=2)
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()

    def _read(self):
        try:
            while True:
                line = self.child.stdout.readline(MAX_FRAME + 1)
                self.replies.put_nowait(line)
                if not line or len(line) > MAX_FRAME:
                    return
        except (ValueError, OSError, queue.Full):
            return

    def request(self, line, seats, timeout=6):
        try:
            self.child.stdin.write((line + "\n").encode("ascii"))
            self.child.stdin.flush()
            reply = self.replies.get(timeout=timeout)
            if not reply.endswith(b"\n") or len(reply) > MAX_FRAME:
                raise ValueError("truncated reply")
            result = json.loads(reply.decode("utf8"))
            if not isinstance(result, dict):
                raise ValueError("invalid reply")
            if result.get("ok") is False:
                err = result.get("error", "当前状态不能执行这项操作")
                reason = result.get("reason", "rejected")
                if not isinstance(err, str) or not isinstance(reason, str):
                    raise ValueError("invalid rejection")
                if reason == "engine":
                    raise Fault(502, reason, "规则进程中断，可尝试恢复上次已确认的局面")
                raise Fault(409, reason, err)
            views = result.get("views")
            if (result.get("ok") is not True or not isinstance(views, list)
                    or len(views) != seats or not all(isinstance(v, dict) for v in views)):
                raise ValueError("invalid player views")
            return views
        except queue.Empty as exc:
            raise Fault(504, "engine_timeout", "规则程序超时，请刷新后重试") from exc
        except (OSError, ValueError, RecursionError) as exc:
            raise Fault(502, "engine_error", "规则程序通信中断，请刷新后重试") from exc

    def close(self):
        try:
            self.child.stdin.close()
        except OSError:
            pass
        try:
            self.child.wait(timeout=0.4)
        except subprocess.TimeoutExpired:
            self.child.kill()
            self.child.wait()
        self.reader.join(timeout=0.4)
        self.child.stdout.close()


@dataclass
class Seat:
    name: str
    last_seen: float
    token: str = field(default_factory=lambda: secrets.token_urlsafe(32), repr=False)
    seq: int = 0
    last_command: str = ""
    online: bool = True


class Room:
    def __init__(self, code, name, password, argv, now):
        self.code = code
        self.argv = argv
        self.lock = threading.Lock()
        self.seats = [Seat(name, now)]
        self.host = 0
        self.revision = 1
        self.touched = now
        self.closed = False
        self.engine = None
        self.views = None
        self.history = []  # Accepted commands only, including the original seed.
        self.salt = secrets.token_bytes(16)
        self.password = self._hash(password) if password else b""
        self.seed = None
        self.chapter = None

    def _hash(self, password):
        return hashlib.pbkdf2_hmac("sha256", password.encode("utf8"), self.salt, 200000)

    def _stop_worker(self):
        if self.engine:
            self.engine.close()
            self.engine = None

    def close(self):
        self.closed = True
        self._stop_worker()

    def refresh(self, now):
        """Lobby seats can expire. Once started, slot indices never change."""
        if self.closed:
            return
        if now - self.touched >= IDLE_TTL:
            self.close()
            return
        owner = self.seats[self.host]
        for seat in self.seats:
            if seat.online and now - seat.last_seen >= HEARTBEAT:
                seat.online = False
                self.revision += 1
        if self.views is None:
            before = len(self.seats)
            self.seats = [s for s in self.seats if now - s.last_seen < LOBBY_GRACE]
            if len(self.seats) != before:
                self.revision += 1
        if not self.seats:
            self.close()
            return
        if owner in self.seats and owner.online:
            self.host = self.seats.index(owner)
        else:
            self.host = next((i for i, seat in enumerate(self.seats) if seat.online), 0)

    def _auth(self, raw):
        if isinstance(raw, str) and raw.isascii() and len(raw) < 128:
            for i, seat in enumerate(self.seats):
                if secrets.compare_digest(seat.token, raw):
                    return i
        raise Fault(401, "invalid_token", "座位凭证失效，请重新加入")

    def state(self, seat):
        player = self.seats[seat]
        return dict(
            ok=True, code=self.code, seat=seat, token=player.token, host=self.host,
            started=self.views is not None, revision=self.revision,
            players=[dict(seat=i, name=p.name, online=p.online) for i, p in enumerate(self.seats)],
            seed=str(self.seed) if self.seed is not None else None, chapter=self.chapter,
            nextSeq=player.seq + 1, game=self.views[seat] if self.views is not None else None
        )

    def _join(self, data, now):
        if self.views is not None:
            raise Fault(409, "already_started", "本局已经开始，请使用原座位凭证重连")
        if len(self.seats) >= 4:
            raise Fault(409, "room_full", "房间已满，最多四名玩家")
        name = player_name(data)
        password = text(data.get("password", ""), 64, "口令")
        if self.password and not secrets.compare_digest(self._hash(password), self.password):
            raise Fault(403, "bad_password", "房间口令不正确")
        if any(s.name.casefold() == name.casefold() for s in self.seats):
            raise Fault(409, "duplicate_name", "房间内已有同名玩家")
        self.seats.append(Seat(name, now))
        self.revision += 1
        self.touched = now
        self.refresh(now)
        return self.state(len(self.seats) - 1)

    def _run(self, line):
        # If the worker died between submitting a command and receiving a reply,
        # reconstruct only committed history. No uncertain command gets counted twice.
        try:
            if self.engine is None:
                self.engine = Engine(self.argv)
                if self.history:
                    deadline = time.monotonic() + 15
                    for logged in self.history:
                        left = deadline - time.monotonic()
                        if left <= 0:
                            raise Fault(504, "engine_timeout", "重建对局超时")
                        try:
                            restored = self.engine.request(logged, len(self.seats), min(6, left))
                        except Fault as exc:
                            raise Fault(502, "replay_error", "已确认的动作无法重放，请检查引擎版本") from exc
                    if restored != self.views:
                        raise Fault(502, "replay_error", "重建的对局与上一次状态不匹配")
            views = self.engine.request(line, len(self.seats))
        except Fault as exc:
            if exc.status >= 500 or not self.history:
                self._stop_worker()
            raise
        self.views = views
        self.history.append(line)
        self.revision += 1

    def _start(self, data):
        if self.views is not None:
            return  # Host may be retrying after a lost response.
        if len(self.seats) < 2 or not all(p.online for p in self.seats):
            raise Fault(409, "not_ready", "需要至少两人且全员在线才能开局")
        seed = data.get("seed")
        seed = secrets.randbits(32) if seed in ("", None) else unsigned(seed, "地图种子")
        chapter = integer(data.get("chapter", 1), 1, 3, "章节")
        self._run(f"start {len(self.seats)} {seed} {chapter}")
        self.seed, self.chapter = seed, chapter

    def _act(self, seat, data, auto):
        if self.views is None:
            raise Fault(409, "not_started", "房主尚未开局")
        player = self.seats[seat]
        seq = integer(data.get("seq"), 1, MAX_U64, "动作序号")
        if auto:
            other = integer(data.get("seat"), 0, len(self.seats) - 1, "代打座位")
            line = f"act {other} auto -1 -1 -1 -1"
        else:
            if "seat" in data or "player" in data:
                raise Fault(400, "bad_action", "动作的发送人由座位凭证决定")
            line = command(seat, data.get("action"))
        if seq == player.seq and line == player.last_command:
            return  # Idempotent retry. Return the newest view, never an older snapshot.
        if seq != player.seq + 1:
            raise Fault(409, "stale_seq", "动作序号已变，请刷新当前局面")
        if auto and self.seats[other].online:
            raise Fault(409, "online", "只可代替已离线的队友操作")
        self._run(line)
        player.seq = seq
        player.last_command = line

    def dispatch(self, op, data, now):
        self.refresh(now)
        if self.closed:
            raise Fault(404, "room_not_found", "房间不存在或已过期")
        if op == "join":
            return self._join(data, now)
        i = self._auth(data.get("token"))
        player = self.seats[i]
        if not player.online:
            player.online = True
            self.revision += 1
        self.touched = player.last_seen = now
        self.refresh(now)
        if op == "state" and type(data.get("since")) is int and data["since"] == self.revision:
            return dict(ok=True, unchanged=True, revision=self.revision, nextSeq=player.seq + 1)
        if op == "leave":
            player.online = False
            self.revision += 1
            if self.views is None:
                # The lobby has no assigned game indices yet.
                player.last_seen = now - LOBBY_GRACE - 1
            self.refresh(now)
            return dict(ok=True, left=True, started=self.views is not None, code=self.code)
        if op in ("start", "auto") and i != self.host:
            raise Fault(403, "host_required", "仅房主可执行此操作")
        try:
            if op == "start":
                self._start(data)
            elif op in ("act", "auto"):
                self._act(i, data, op == "auto")
            elif op != "state":
                raise Fault(404, "not_found", "没有该接口")
        except Fault as exc:
            exc.payload["nextSeq"] = player.seq + 1
            raise
        return self.state(i)


class Rooms:
    """The registry lock never covers I/O or a wait for another room's engine."""

    def __init__(self, argv, max_rooms=64, clock=time.monotonic):
        self.argv = argv
        self.max_rooms = max_rooms
        self.clock = clock
        self.lock = threading.Lock()
        self.by_code = {}

    def call(self, op, data):
        if op == "create":
            name = player_name(data)
            password = text(data.get("password", ""), 64, "口令")
            room = Room("", name, password, self.argv, self.clock())
            with self.lock:
                if len(self.by_code) >= self.max_rooms:
                    raise Fault(503, "server_full", "房间数已达上限，稍后重试")
                while not room.code or room.code in self.by_code:
                    room.code = "".join(secrets.choice(CODE_ALPHABET) for _ in range(6))
                snapshot = room.state(0)
                self.by_code[room.code] = room
                return snapshot
        code = text(data.get("code", ""), 16, "房间码").strip().upper()
        with self.lock:
            room = self.by_code.get(code)
        if not room:
            raise Fault(404, "room_not_found", "房间不存在或已过期")
        with room.lock:
            try:
                return room.dispatch(op, data, self.clock())
            finally:
                if room.closed:
                    self._forget(room)

    def _forget(self, room):
        with self.lock:
            if self.by_code.get(room.code) is room:
                del self.by_code[room.code]

    def sweep(self):
        with self.lock:
            rooms = list(self.by_code.values())
        for room in rooms:
            if room.lock.acquire(blocking=False):
                try:
                    room.refresh(self.clock())
                    if room.closed:
                        self._forget(room)
                finally:
                    room.lock.release()

    def close(self):
        with self.lock:
            rooms = list(self.by_code.values())
            self.by_code.clear()
        for room in rooms:
            with room.lock:
                room.close()
