"""Windows room and expedition controller. The original C++ stage owns combat."""
from pathlib import Path
import queue
import secrets
import sys
import threading
import time
import tkinter as tk
from tkinter import messagebox

if not getattr(sys, "frozen", False):
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from coop.lan.battle import Battle, native_phase
from coop.lan.discovery import PORT, adapters, find_rooms, invitation, port_number
from coop.lan.lobby import CHAPTERS, Lobby
from coop.lan.session import Link, Settings
from coop.lan.play import PlayView

BASE, MUTED = "#070e12", "#adbfbe"
GOLD, GREEN, WARN = "#edc78b", "#85ddcd", "#ffad86"
CLIENT = "卡组构筑冒险   ·   局域网联机"


def resources():
    if getattr(sys, "frozen", False):
        d = Path(sys._MEIPASS)
        return d / "art", d / "deck_lan_engine.exe", d / "native/deck_lan_battle.exe"
    from coop.lan.package import prepare, DEFAULT_ENGINE, DEFAULT_BATTLE
    return prepare(), DEFAULT_ENGINE, DEFAULT_BATTLE


class Desktop:
    def __init__(self, root, assets, engine, battle_exe, smoke=None):
        self.root, self.assets, self.engine = root, assets, engine
        self.battle_exe, self.smoke = battle_exe, smoke
        self.battle = self.play = self.link = self.state = None
        self.stages = []
        self.start_time = None
        self.moves = []
        self.combo_trace = []
        self.dialog = False
        root.title(CLIENT)
        root.configure(bg=BASE)
        root.minsize(1024, 660)
        w = min(1320, max(1024, root.winfo_screenwidth()-40))
        h = min(824, max(660, root.winfo_screenheight()-95))
        root.geometry(f"{w}x{h}")
        root.protocol("WM_DELETE_WINDOW", lambda: self.leave(True))
        root.bind("<F11>", lambda _: root.attributes("-fullscreen", not root.attributes("-fullscreen")))
        root.bind("<Escape>", lambda _: root.attributes("-fullscreen", False))
        root.bind("<Return>", self._enter)
        if (assets / "lan.ico").exists():
            root.iconbitmap(str(assets / "lan.ico"))
        self.busy = self.offline = self.closing = self.exiting = False
        self.tab = "host"
        self.error = self.notice_timer = None
        self.hint, self.hint_color = "", MUTED
        self.search_results = queue.Queue()
        self.searching = False
        self.networks = adapters()
        self.name = tk.StringVar(root, f"旅人{secrets.randbelow(900)+100}")
        self.nic = tk.StringVar(root, self.networks[0].label)
        self.port = tk.StringVar(root, str(PORT))
        self.visible = tk.BooleanVar(root, True)
        self.address = tk.StringVar(root)
        self.code = tk.StringVar(root)
        self.seed = tk.StringVar(root, "42")
        self.chapter = tk.StringVar(root, CHAPTERS[0])
        self.bar = tk.Label(root, anchor="w", font=("Microsoft YaHei UI",-14), bg="#06111d", fg=MUTED, padx=20)
        self.area = tk.Frame(root, bg=BASE)
        self.lobby = Lobby(root, self)
        self.home()
        self.timer = root.after(32, self.tick)

    def _enter(self, _):
        if not self.link and isinstance(self.root.focus_get(), tk.Entry):
            self.connect()

    def status(self, message=None, color=MUTED, seconds=0):
        if self.notice_timer:
            self.root.after_cancel(self.notice_timer)
            self.notice_timer = None
        if not message:
            if self.link and self.state:
                s = self.link.settings
                if self.state["started"]:
                    info = "房主" if s.hosting else f"队员 {self.state['seat']+1}"
                    online = sum(p["online"] for p in self.state["players"])
                    message = f"{info}    ·    {online} 人在线        |        种子 {self.state['seed']}        |        F11 全屏"
                elif s.address.startswith("127."):
                    message = "本机测试房间。跨电脑游玩时，请选择无线或有线网卡的地址。"
                elif s.hosting:
                    message = "将邀请交给同一局域网的队友。房主离开后，本局结束。"
                else:
                    message = "已连接房主，请保持窗口开启。"
                color = GREEN
            else:
                message = ("选择队友能访问的网卡。房主离开后，本局结束。" if self.tab=="host" else
                           "可以查找同网段的队伍，也可以粘贴房主复制的完整邀请。")
        self.hint, self.hint_color = message, color
        self.bar.config(text=message, fg=color)
        if self.play is None:
            self.lobby.redraw()
        if seconds:
            self.notice_timer = self.root.after(int(1000*seconds), self.status)

    def home(self, tab=None):
        if self.link:
            return
        if tab:
            self.tab = tab
        self.bar.pack_forget()
        self.area.pack_forget()
        self.lobby.place(relwidth=1, relheight=1)
        self.status()

    def refresh(self):
        if not self.link:
            self.networks = adapters()
            self.nic.set(self.networks[0].label)
            self.home()

    def search(self):
        if self.searching or self.link:
            return
        self.searching = True
        self.lobby.redraw()
        def worker():
            try:
                self.search_results.put(find_rooms())
            except OSError:
                self.search_results.put([])
        threading.Thread(target=worker, daemon=True).start()

    def connect(self):
        if self.link or self.closing:
            return
        try:
            name = self.name.get().strip()
            if not name or len(name) > 16:
                raise ValueError("请填写 1 至 16 个字符的昵称")
            if not self.battle_exe.is_file() or not self.engine.is_file():
                raise ValueError("原生战斗组件不完整，请重新解压客户端。")
            if self.tab == "host":
                adapter = next(a for a in self.networks if a.label == self.nic.get())
                settings = Settings(name, adapter.address, port_number(self.port.get()),
                                    adapter=adapter, visible=self.visible.get())
            else:
                settings = Settings(name, *invitation(self.address.get(), self.code.get()))
        except ValueError as exc:
            self.status(str(exc), WARN)
            return
        self.run(settings)

    def run(self, settings):
        self.link = Link(settings, self.engine)
        self.status("正在创建房间…" if settings.hosting else "正在连接房主…", GOLD)

    def invite(self):
        peer = self.link.peer
        return f"{self.link.settings.address}:{peer.port}#{peer.code}"

    def copy_invite(self):
        try:
            self.root.clipboard_clear()
            self.root.clipboard_append(self.invite())
            self.status("已复制。让队友在加入房间时粘贴至地址栏。", GREEN, 6)
        except tk.TclError:
            self.status("剪贴板不可用。请把房主地址、端口和房间码告知队友。", WARN, 6)

    def start(self):
        self.send("start", dict(chapter=CHAPTERS.index(self.chapter.get())+1, seed=self.seed.get().strip()))

    def send(self, op, data=None):
        if self.offline or self.busy or self.closing or not self.link or not self.state:
            return False
        data = dict(data or {})
        if op in ("act", "auto"):
            data["seq"] = self.state["nextSeq"]
        if op == "act":
            data["action"] = dict(data["action"])
            data["action"].setdefault("ticket", self.state["game"]["ticket"])
        self.busy = True
        self.link.commands.put((op, data))
        return True

    def _close_stage(self):
        if self.battle:
            self.battle.close()
            self.stages = [t for t in self.stages if t.is_alive()] + [self.battle.reaper]
            self.battle = None
            self.start_time = None
            if not self.exiting:
                self.root.deiconify()

    def _battle_error(self, message):
        self._close_stage()
        self.error = message
        self.stop()

    def _pump_battle(self):
        if self.battle and self.start_time and time.monotonic()-self.start_time > 30:
            self._battle_error("原生战场加载超时，请检查显卡驱动和游戏文件。")
            return
        while self.battle and not self.battle.commands.empty() and not self.closing:
            event = self.battle.commands.get()
            op = event.pop("op")
            if op == "ready":
                self.start_time = None
                self.root.withdraw()
            elif op == "closed":
                self._battle_error("原生战场意外关闭，请检查图形驱动和游戏文件。")
            elif op == "leave":
                self.root.deiconify()
                self.leave()
                if not self.closing and self.battle:
                    self.root.withdraw()
            elif not self.send(op, event):
                self.battle.publish(self.state, "ack", "正在同步，请稍后再试。")

    def show(self, snap, result=False):
        self.state = snap
        if self.smoke and snap["game"] and snap["game"]["phase"] == "battle":
            g = snap["game"]
            if g["turn"] == 1 and g["enemies"]:
                played = g.get("resolved") or {}
                point = (len(g.get("queue", [])), played.get("id", 0), played.get("seat"),
                         g["enemies"][0]["hp"], g["players"][snap["seat"]]["energy"])
                if not self.combo_trace or self.combo_trace[-1] != point:
                    self.combo_trace.append(point)
        if self.smoke and result and snap["game"]:
            g = snap["game"]
            self.moves.append((g["revision"], g["phase"], g["turn"]))
        if snap["started"]:
            if self.play is None:
                self.lobby.place_forget()
                self.bar.pack(side="bottom", fill="x", ipady=5)
                self.area.pack(fill="both", expand=True)
                self.play = PlayView(self.area, self.assets, self.send, self.leave)
                self.play.pack(fill="both", expand=True)
            if native_phase(snap):
                opening = not self.battle
                if opening:
                    self.play.update_state(snap)
                    try:
                        self.battle = Battle(self.battle_exe, self.smoke)
                        self.start_time = time.monotonic()
                    except OSError:
                        self._battle_error("无法启动原生战斗组件，请检查游戏文件。")
                        return
                self.battle.publish(snap, "ack" if result and not opening else "state")
            else:
                if self.battle:
                    if result:
                        self.battle.publish(snap, "ack")
                    self._close_stage()
                self.play.update_state(snap)
        else:
            self.lobby.redraw()
        if not self.notice_timer and not self.offline:
            self.status()

    def leave(self, exit_app=False):
        if self.closing or self.dialog:
            return
        if self.link and self.state:
            text = ("你是房主。退出将结束全队的本局游戏，确认解散房间吗？"
                    if self.link.settings.hosting else
                    ("主动退出后，本局将无法以原席位重新加入。确定退出吗？"
                     if self.state["started"] else "确定离开当前房间吗？"))
            self.dialog = True
            try:
                ok = messagebox.askokcancel("离开房间", text, parent=self.root)
            finally:
                self.dialog = False
            if not ok:
                return
        self.stop(exit_app)

    def stop(self, exit_app=False):
        self.exiting = exit_app
        if not self.link:
            if exit_app:
                self.root.destroy()
            return
        self.closing = True
        self._close_stage()
        self.status("正在离开房间…")
        self.link.stop()

    def finish(self, error=None):
        self._close_stage()
        if self.play is not None:
            self.play.destroy()
            self.play = None
        self.link = self.state = None
        self.busy = self.offline = self.closing = False
        if self.exiting:
            self.root.destroy()
        else:
            self.home()
            if error:
                self.status(error, WARN)

    def tick(self):
        if not self.search_results.empty():
            matches = self.search_results.get()
            self.searching = False
            if self.tab == "join" and self.link is None:
                if matches:
                    self.address.set(matches[0])
                    self.code.set("")
                    self.status(f"已找到 {len(matches)} 个房间。填入房主提供的六位房间码即可加入。", GREEN)
                    if len(matches) > 1:
                        self.lobby.popup(551,362,self.address,matches)
                else:
                    self.status("未发现房间。可粘贴邀请，或手动输入房主地址和房间码。", GOLD)
        while self.link and not self.link.events.empty():
            event, data = self.link.events.get()
            if event == "closed":
                self.finish(self.error)
                self.error = None
                if self.exiting:
                    return
            elif event == "fatal":
                self.error = data
                self.closing = True
                self.status(data, WARN)
            elif not self.closing:
                if event in ("state", "result"):
                    if event == "result":
                        self.busy = False
                    self.show(data, result=(event=="result"))
                elif event == "offline":
                    self.offline = True
                    if self.battle:
                        self.battle.publish(self.state, "notice", "正在重连房主，请保持窗口开启。")
                    self.status("与房主断开，正在尝试恢复原席位。请保持窗口开启。", WARN)
                elif event == "online":
                    self.offline = False
                    if self.battle:
                        self.battle.publish(self.state, "notice", "已重新连接房主。")
                    self.status("已重新连接房主，正在同步最新战局。", GREEN, 2)
                elif event in ("notice", "failed"):
                    if event == "failed":
                        self.busy = False
                        if self.battle:
                            self.battle.publish(self.state, "ack", data)
                    self.status(data, WARN, 7)
        if not self.dialog:
            self._pump_battle()
        self.timer = self.root.after(32, self.tick)


def main():
    if sys.platform == "win32":
        import ctypes
        ctypes.windll.user32.SetProcessDPIAware()
    root = tk.Tk()
    if "--self-test" in sys.argv:
        root.withdraw()
        from coop.lan.selftest import check
        try:
            check(root, *resources(), Desktop)
        except Exception:
            import traceback
            if getattr(sys, "frozen", False):
                import tempfile
                with (Path(tempfile.gettempdir()) / "DeckAdventureLAN-selftest.txt").open("w", encoding="utf-8") as report:
                    traceback.print_exc(file=report)
            else:
                traceback.print_exc()
            return 1
        return 0
    app = Desktop(root, *resources())
    root.mainloop()
    for thread in app.stages:
        thread.join(5)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
