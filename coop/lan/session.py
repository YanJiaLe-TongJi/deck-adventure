"""One worker per desktop session. Never call Tk from a socket thread."""
from dataclasses import dataclass
from pathlib import Path
from queue import Empty, Queue
import threading
import time

from coop.lan.discovery import Adapter, Responder
from coop.lan.net import Guest, Host
from coop.server.room import Fault


@dataclass(frozen=True)
class Settings:
    name: str
    address: str
    port: int
    code: str = ""
    adapter: Adapter | None = None
    visible: bool = True

    @property
    def hosting(self):
        return self.adapter is not None


def connection_error(exc, hosting):
    if isinstance(exc, Fault):
        return str(exc)[:110]
    if hosting:
        return "无法开房。请刷新网卡并选择本机地址，或更换已被占用的端口。"
    return "无法连接房主。请核对地址和端口，确认在同一局域网，且房主程序允许局域网连接。"


class Link:
    def __init__(self, settings: Settings, engine: Path):
        self.settings = settings
        self.engine = engine
        self.commands = Queue()
        self.events = Queue()
        self.stopping = threading.Event()
        self.peer = None
        self.responder = None
        self.thread = threading.Thread(target=self._worker, daemon=True)
        self.thread.start()

    def stop(self):
        self.stopping.set()
        self.commands.put(None)

    def _worker(self):
        s = self.settings
        try:
            if s.hosting:
                self.peer = Host(s.address, s.port, s.name, self.engine)
            else:
                self.peer = Guest(s.address, s.port, s.code, s.name)
            initial = self.peer.call("state")
            if s.hosting and s.visible and not s.adapter.loopback:
                try:
                    self.responder = Responder(s.adapter, self.peer.port)
                except OSError:
                    self.events.put(("notice", "房间查找不可用。请复制邀请给队友，仍可直接加入。"))
            self.events.put(("state", initial))
            self._sync(initial)
        except (OSError, Fault, ValueError) as exc:
            self.events.put(("fatal", connection_error(exc, s.hosting)))
        finally:
            if self.responder:
                self.responder.close()
            if s.hosting and self.peer:
                self.peer.close(notify=True)
            elif self.peer:
                self.peer.close()
            self.events.put(("closed", None))

    def _sync(self, initial):
        revision = initial["revision"]
        battle = bool(initial.get("game") and initial["game"]["phase"] == "battle")
        lost_at = None
        while not self.stopping.is_set():
            try:
                job = self.commands.get(timeout=.06 if battle else .24)
                if job is None:
                    break
                op, data = job
            except Empty:
                op, data = "state", {"since": revision}
            try:
                result = self.peer.call(op, data)
                if lost_at is not None:
                    self.events.put(("online", None))
                    lost_at = None
                if not result.get("unchanged"):
                    if result["started"] and self.responder:
                        self.responder.close()
                        self.responder = None
                    revision = result["revision"]
                    battle = bool(result.get("game") and result["game"]["phase"] == "battle")
                    self.events.put(("state" if op == "state" else "result", result))
            except Fault as exc:
                if exc.payload["reason"] in ("room_closed", "room_not_found", "invalid_token", "version_mismatch", "bad_frame"):
                    self.events.put(("fatal", str(exc)))
                    return
                self.events.put(("notice" if op == "state" else "failed", str(exc)))
                # A stale click must never be sent again against a different view.
                revision = -1
            except OSError:
                if self.settings.hosting:
                    self.events.put(("fatal", "房间服务已停止。"))
                    return
                if op != "state":
                    self.events.put(("failed", "连接中断，正在同步房间。"))
                if lost_at is None:
                    lost_at = time.monotonic()
                    self.events.put(("offline", None))
                if time.monotonic() - lost_at > 35:
                    self.events.put(("fatal", "房主已离开或网络持续中断。请确认房间仍在，再重新加入。"))
                    return
                revision = -1
                self.stopping.wait(.75)
