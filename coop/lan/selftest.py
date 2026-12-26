"""Offscreen test through four real desktops and their normal TCP command workers."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import time
import tkinter as tk

from coop.lan.discovery import adapters
from coop.lan.session import Settings


def check(root, assets, engine, battle_exe, desktop, capture=None, output=None):
    tmp = TemporaryDirectory()
    output = Path(output or tmp.name)
    clients = []
    errors = []
    root.report_callback_exception = lambda exc, value, tb: errors.append(value.with_traceback(tb))

    def wait_for(condition, timeout=9):
        deadline = time.monotonic() + timeout
        while True:
            root.update()
            if errors:
                raise errors[0]
            if condition():
                break
            if time.monotonic() >= deadline:
                raise AssertionError([c.bar.cget("text") for c in clients])
            time.sleep(.01)

    def saved(name):
        # The async PNG writer may have created an empty file on this tick.
        for c in clients:
            error = c.smoke / "error.txt"
            if error.exists() and error.stat().st_size:
                raise AssertionError(error.read_text(encoding="utf-8"))
            path = c.smoke / name
            if not path.exists() or path.stat().st_size <= 4096:
                return False
        return True

    def shot(label, client):
        if capture is not None:
            wait_for(lambda: not client.lobby.pending and (not client.play or not client.play.pending))
            root.update_idletasks()
            capture(label, client)

    def press(c, kind, index=-1):
        wait_for(lambda: not c.busy and (kind, index) in c.play.hitboxes)
        x, y, w, h = c.play.hitboxes[kind, index]
        for event in ("<ButtonPress-1>", "<ButtonRelease-1>"):
            c.play.canvas.event_generate(event, x=(x+w)//2, y=(y+h)//2)

    def synced(fn):
        return all(c.play and not c.busy and fn(c.state["game"]) for c in clients)

    def create(name):
        w = tk.Toplevel(root)
        w.withdraw()
        w.overrideredirect(True)
        w.attributes("-alpha", 0)
        shots = output / str(len(clients))
        shots.mkdir(parents=True, exist_ok=True)
        (shots / "combo").touch()
        (shots / "go").unlink(missing_ok=True)
        for name_png in ("02-aim.png", "03-queue.png", "04-round.png", "error.txt"):
            (shots / name_png).unlink(missing_ok=True)
        app = desktop(w, assets, engine, battle_exe, shots)
        w.geometry("1248x758+-5000+100")
        w.deiconify()
        app.name.set(name)
        clients.append(app)
        return app

    loop = adapters()[-1]
    try:
        host = create("小队长")
        host.nic.set(loop.label)
        host.lobby.redraw()
        shot("lanHome", host)
        host.run(Settings(host.name.get(), loop.address, 0, adapter=loop, visible=False))
        wait_for(lambda: host.state is not None)
        for i, name in enumerate(("白桦", "青禾", "远舟"), 2):
            companion = create(name)
            companion.home("join")
            companion.address.set(host.invite())
            wait_for(lambda: "connect" in companion.lobby.controls)
            if i == 2:
                shot("lanJoin", companion)
            companion.lobby.invoke("connect")
            wait_for(lambda: all(c.state and len(c.state["players"]) == i for c in clients))
        shot("lan0", host)
        wait_for(lambda: "start" in host.lobby.controls)
        host.lobby.invoke("start")
        wait_for(lambda: synced(lambda g: g["phase"] == "map"))
        for c in clients:
            c.play.sound = False
        shot("lanMap", host)
        for c in clients:
            press(c, "move", 5)
        wait_for(lambda: synced(lambda g: g["current"] == 5 and g["ap"] == 9))
        guest = clients[1]
        press(guest, "interact", guest.state["game"]["interactions"][0]["id"])
        wait_for(lambda: saved("02-aim.png"), 20)
        for c in reversed(clients):
            (c.smoke / "go").touch()
        wait_for(lambda: saved("03-queue.png"), 9)
        wait_for(lambda: synced(lambda g: g["turn"] == 2), 30)
        wait_for(lambda: saved("04-round.png"), 12)
        if any((c.smoke / "record").exists() for c in clients):
            end = time.monotonic() + .65
            wait_for(lambda: time.monotonic() > end)
        for client in clients:
            g = client.state["game"]
            trace = client.combo_trace
            assert max(p[0] for p in trace) == 8, trace
            assert all(p[3:] == (72, 3) for p in trace if p[1] == 0), trace
            results = {p[1]: p[2:4] for p in trace if p[1]}
            assert list(results.items()) == [(i, ((i-1)//2, 72-6*i)) for i in range(1,9)], trace
            assert g["enemies"][0]["hp"] == 24 and not g["queue"]
            assert [p["hp"] for p in g["players"]] == [72,73,80,80]
            for name in ("01-hand.png","02-aim.png","03-queue.png","03-play.png","03-all.png","04-enemy.png","04-response.png","04-round.png"):
                assert (client.smoke/name).stat().st_size > 4096
        turns = [turn for _,turn in sorted(c.moves[-1][::2] for c in clients)]
        if turns != [1,1,1,2]:
            raise AssertionError(turns)
        host.stop()
        wait_for(lambda: all(c.link is None for c in clients), 9)
        if any("房主已解散" not in c.bar.cget("text") for c in clients[1:]):
            raise AssertionError("guests did not receive the host's disband notice")
        return turns
    finally:
        if clients:
            data = {"fields": ["queued", "resolved_id", "seat_zero_based", "enemy_hp", "energy"],
                    "clients": [c.combo_trace for c in clients]}
            (output/"trace.json").write_text(json.dumps(data), encoding="utf-8")
        for c in reversed(clients):
            c.stop()
        try:
            wait_for(lambda: all(not c.link for c in clients), 6)
        finally:
            root.destroy()
            for client in clients:
                for thread in client.stages:
                    thread.join(5)
            tmp.cleanup()
