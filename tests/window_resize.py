"""Check resizing, letterboxed mouse input, maximize and restore in the Windows client."""
import argparse
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import tempfile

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
            style = user.GetWindowLongW(w.hwnd, -16)
            assert style & 0x40000 and style & 0x10000, "Missing resize border or maximize button"
            for width, height, wide in [(1000, 430, True), (740, 650, False)]:
                assert user.SetWindowPos(w.hwnd, None, 20, 20, width, height, 0x4)
                until(lambda: w.bounds()[2:], lambda s: (s[0] / s[1] > 16 / 9) == wide)
                if wide:
                    w.click(470, 111)
                    w.observe(["ACT1 NEOW"])
                else:
                    w.click(380, 251)
                    w.observe(["ACT1 MAP"])
            restored = w.bounds()[2:]
            user.ShowWindow(w.hwnd, 3)
            until(lambda: user.IsZoomed(w.hwnd), bool)
            w.click(475, 343)
            w.observe(["ACT1 DECK"])
            user.ShowWindow(w.hwnd, 9)
            until(lambda: w.bounds()[2:], lambda s: s == restored)
            w.click(568, 298)
            w.observe(["ACT1 MAP"])
    print("PASS: native resize border, wide and tall mouse input, maximize and restore")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    run(parser.parse_args().game.resolve())
