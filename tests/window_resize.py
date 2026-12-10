"""Check resizing, letterboxed mouse input, maximize and restore in the Windows client."""
import argparse
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import re
import tempfile

from chapter_gui import choose_road
from game_window import game_window, until


def run(exe):
    user = ctypes.windll.user32
    user.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
    user.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                  ctypes.c_int, ctypes.c_int, wintypes.UINT]
    user.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
    user.IsZoomed.argtypes = [wintypes.HWND]
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, LOCALAPPDATA=tmp)
        with game_window(exe, arguments=["--gui-test"], env=env) as w:
            w.observe(["ACT1 MENU"])
            w.click(320, 87)
            w.click(255, 300)  # Video tab.
            before = w.bounds()[2:]
            w.click(425, 177)
            resized = until(lambda: w.bounds()[2:], lambda size: size != before)
            w.click(425, 224)
            until(lambda: w.bounds()[2:], lambda size: size != resized)
            w.click(425, 224)
            until(lambda: w.bounds()[2:], lambda size: size == resized)
            w.key(27)
            style = user.GetWindowLongW(w.hwnd, -16)
            assert style & 0x40000 and style & 0x10000, "Missing resize border or maximize button"
            for width, height, wide in [(1000, 430, True), (740, 650, False)]:
                assert user.SetWindowPos(w.hwnd, None, 20, 20, width, height, 0x4)
                until(lambda: w.bounds()[2:], lambda s: (s[0] / s[1] > 16 / 9) == wide)
                if wide:
                    w.click(320, 129)
                    w.observe(["page=1"])
                    w.click(149, 203)
                    w.observe(["page=2"])
                    w.click(150, 87)  # Compact difficulty selector on a wide viewport.
                    w.observe(["asc=1"])
                    w.click(22, 87)
                    w.observe(["asc=0"])
                    w.click(574, 25)  # Start in the lower-right corner.
                    w.observe(["ACT1 NEOW"])
                else:
                    w.click(380, 251)
                    w.observe(["ACT1 MAP"])
            restored = w.bounds()[2:]
            user.ShowWindow(w.hwnd, 3)
            until(lambda: user.IsZoomed(w.hwnd), bool)
            w.click(475, 342)  # Floating deck control on the fork.
            w.observe(["ACT1 DECK"])
            user.ShowWindow(w.hwnd, 9)
            until(lambda: w.bounds()[2:], lambda s: s == restored)
            w.click(568, 298)
            state = w.observe(["ACT1 MAP", " e"])
            first = re.search(r" e(\d+)=", state)
            assert first, state
            choose_road(w, int(first[1]))
            w.observe(["ACT1 FIGHT", "floor=2"])
    print("PASS: native resize border, wide and tall mouse input, maximize and restore")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    run(parser.parse_args().game.resolve())
