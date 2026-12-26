"""Pipe between the desktop session and the original Cocos2d-x BattleStage."""
import json
from pathlib import Path
from queue import SimpleQueue
import subprocess
import threading


def native_phase(snapshot):
    g = snapshot.get("game")
    if not g:
        return False
    return (g["phase"] == "battle" or
            g["phase"] == "choice" and g["screen"] == "战利品"
            and not g["players"][snapshot["seat"]]["ready"] and bool(g["choices"]))


class Battle:
    def __init__(self, exe: Path, smoke=None):
        args = [str(exe)]
        if smoke:
            Path(smoke).mkdir(exist_ok=True, parents=True)
            args.extend(["--smoke", str(Path(smoke).resolve())])
        self.commands = SimpleQueue()
        self.outbound = SimpleQueue()
        self.stopping = False
        self.child = subprocess.Popen(args, cwd=str(exe.parent), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                      stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.writer = threading.Thread(target=self._write, daemon=True)
        self.reader.start()
        self.writer.start()

    def _read(self):
        try:
            for raw in self.child.stdout:
                try:
                    event = json.loads(raw)
                except (ValueError, UnicodeError):
                    continue
                if isinstance(event, dict) and event.get("op") in ("act", "auto", "leave", "ready"):
                    self.commands.put(event)
        finally:
            self.child.stdout.close()
            self.commands.put({"op": "closed"})

    def _write(self):
        try:
            while True:
                frame = self.outbound.get()
                if frame is None:
                    break
                self.child.stdin.write(frame)
                self.child.stdin.flush()
        except OSError:
            pass
        finally:
            try:
                self.child.stdin.close()
            except OSError:
                pass

    def publish(self, state, kind="state", error=""):
        if self.stopping:
            return
        # Never pass credentials out of the local network layer.
        payload = {k: v for k, v in state.items() if k != "token"}
        packet = dict(type=kind, snapshot=payload, ok=not error, error=error)
        self.outbound.put(json.dumps(packet, ensure_ascii=False, separators=(",", ":")).encode("utf-8") + b"\n")

    def close(self):
        if not self.stopping:
            self.stopping = True
            self.outbound.put(b'{"type":"stop"}\n')
            self.outbound.put(None)
            self.reaper = threading.Thread(target=self._reap, daemon=True)
            self.reaper.start()

    def _reap(self):
        try:
            self.child.wait(timeout=4)
        except subprocess.TimeoutExpired:
            self.child.terminate()
            self.child.wait()
        self.reader.join(1)
        self.writer.join(1)
