"""Walk the real Win32 client through day, dusk, lockdown and a forced intercept."""
import argparse
import ctypes
import os
from pathlib import Path
import re
import tempfile
import time

from game_window import game_window


def run(game, evidence):
    with tempfile.TemporaryDirectory(prefix="valley-client-") as work:
        local = Path(work) / "DeckAdventure"
        with game_window(game, evidence, ["--gui-test"], env=dict(os.environ, LOCALAPPDATA=work)) as w:
            w.observe(["ACT1 MENU"])
            for page in ["page=1", "page=2", "ACT1 MAP"]:
                w.key(13)
                w.observe([page])
            opening = w.observe(["landmark=0", "ap=10", "alert=0", "view=overview"])
            w.screenshot("01-day")
            save = local / "campaign-v2.save"
            original = save.read_bytes()
            x, y = map(int, re.search(r" r5=(\d+),(\d+)", opening).groups())
            w.click(x, y)
            w.observe(["route=5", "view=near", "site=5"])
            assert original == save.read_bytes(), "Inspecting a landmark consumed an action"
            w.key(77)
            w.observe(["view=overview", "landmark=0"])
            assert original == save.read_bytes(), "Returning to the overview consumed an action"
            w.click(x, y)
            w.observe(["view=near", "site=5"])
            w.key(13)
            w.observe(["ACT1 EVENT"])
            w.key(49)
            field = w.observe(["ACT1 MAP", "landmark=5", "ap=9", "view=near", "site=5"])
            assert " r7=" in field, "South gate must be a clickable exit from the wheat checkpoint"
            for step in range(2, 12):
                target = 5 if step % 2 else 0
                if step == 2:
                    w.click(*map(int, re.search(r" r0=(\d+),(\d+)", field).groups()))
                else:
                    w.key(50 if target == 5 else 49)
                w.observe([f"landmark={target}", f"ap={max(0,10-step)}", f"alert={max(0,step-10)}"])
            w.screenshot("02-alert")
            w.key(27)
            w.observe(["ACT1 MENU"])
            w.key(13)
            w.observe(["ACT1 MAP", "landmark=5", "alert=1"])
            # Post an input without waiting for the cinematic to finish, to capture the actual wave.
            def post(key):
                user = ctypes.windll.user32
                param = 1 | (user.MapVirtualKeyW(key, 0) << 16)
                user.PostMessageW(w.hwnd, 0x100, key, param)
                user.PostMessageW(w.hwnd, 0x101, key, param | 0xC0000000)
            post(49)
            time.sleep(.15)
            post(51)  # A second movement input while the pawn is walking must be ignored.
            time.sleep(2.45)
            w.screenshot("03-roar")
            w.observe(["ACT1 MAP", "landmark=0", "alert=2"])
            w.screenshot("04-lockdown")
            post(49)  # Unvisited ordinary combat at the wheat field is interrupted.
            time.sleep(2)
            w.screenshot("05-chase")
            w.observe(["ACT1 FIGHT", "turn=1"])
            w.screenshot("06-intercept")
            assert save.read_text().splitlines()[-1]=="SAVE 14"
            print("PASS map picking, single settlement, save/resume, three alerts, forced fight")


if __name__ == "__main__":
    args = argparse.ArgumentParser()
    args.add_argument("game", type=Path)
    args.add_argument("--evidence", type=Path)
    options=args.parse_args()
    run(options.game.resolve(),options.evidence)
