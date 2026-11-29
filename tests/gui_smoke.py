"""Exercise the Windows game through its own HWND. Optional screenshots need Pillow."""

import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import subprocess
import sys
import time


def until(fetch, predicate, timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = fetch()
        if predicate(value):
            return value
        time.sleep(0.04)
    raise AssertionError(f"GUI timeout. Last observation: {value!r}")


def run(executable, evidence):
    user = ctypes.WinDLL("user32", use_last_error=True)
    user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    user.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user.ClientToScreen.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.POINT)]
    user.SetForegroundWindow.argtypes = [wintypes.HWND]
    user.SetProcessDPIAware()
    if evidence:
        from PIL import ImageGrab

        evidence.mkdir(parents=True, exist_ok=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    position = wintypes.POINT()
    user.GetCursorPos(ctypes.byref(position))
    proc = subprocess.Popen([str(executable)], cwd=executable.parent)
    hwnd = None
    trace = []
    try:
        def title(handle):
            value = ctypes.create_unicode_buffer(384)
            user.GetWindowTextW(handle, value, len(value))
            return value.value

        def find():
            if proc.poll() is not None:
                raise RuntimeError(f"Game exited at startup: {proc.returncode}")
            handles = []

            @callback_type
            def collect(handle, _):
                owner = wintypes.DWORD()
                user.GetWindowThreadProcessId(handle, ctypes.byref(owner))
                if owner.value == proc.pid and title(handle).startswith("Deck Adventure"):
                    handles.append(handle)
                return True

            user.EnumWindows(collect, 0)
            return handles[0] if handles else None

        hwnd = until(find, bool, 20)
        user.SetForegroundWindow(hwnd)
        read = lambda: title(hwnd)

        def observe(contains):
            current = until(read, lambda s: all(part in s for part in contains))
            trace.append(current)
            return current

        def key(code):
            before = read()
            scan = user.MapVirtualKeyW(code, 0)
            param = 1 | (scan << 16)
            assert user.PostMessageW(hwnd, 0x0100, code, param)
            assert user.PostMessageW(hwnd, 0x0101, code, param | 0xC0000000)
            return until(read, lambda s: s != before)

        def bounds():
            client = wintypes.RECT()
            assert user.GetClientRect(hwnd, ctypes.byref(client))
            origin = wintypes.POINT(0, 0)
            assert user.ClientToScreen(hwnd, ctypes.byref(origin))
            return origin.x, origin.y, client.right, client.bottom

        def screenshot(name):
            if not evidence:
                return
            time.sleep(0.35)
            x, y, w, h = bounds()
            image = ImageGrab.grab(bbox=(x, y, x + w, y + h), all_screens=True)
            image.save(evidence / f"{name}.png")

        def click(x, y):
            before = read()
            left, top, w, h = bounds()
            cx, cy = x * w // 640, (360 - y) * h // 360
            user.SetCursorPos(left + cx, top + cy)
            packed = cx | (cy << 16)
            assert user.PostMessageW(hwnd, 0x0200, 0, packed)
            assert user.PostMessageW(hwnd, 0x0201, 1, packed)
            time.sleep(0.04)
            assert user.PostMessageW(hwnd, 0x0202, 0, packed)
            return until(read, lambda s: s != before)

        initial = observe(["手动", "玩家行动", "T1 HP 12 / FOE 18 / EN 2", "攻击5"])
        screenshot("01-opening")
        click(70, 62)
        observe(["手动", "FOE 18 / EN 1", "防御4"])
        screenshot("02-poison-intent")
        for code in ("2", " ", " ", "3", " ", " ", "2", " "):
            key(ord(code))
        observe(["手动", "胜利", "T3 HP 12 / FOE 0"])
        screenshot("03-manual-win")
        key(ord("R"))
        assert read() == initial
        key(ord("S"))
        observe(["回放 0/9", "T1 HP 12 / FOE 18 / EN 2", "攻击5"])
        for step in range(1, 10):
            key(32)
            observe([f"回放 {step}/9"])
        observe(["胜利", "T3 HP 12 / FOE 0"])
        screenshot("04-replay-win")
        key(ord("R"))
        assert read() == initial
        for _ in range(6):
            key(32)
        observe(["手动", "失败", "HP 0"])
        screenshot("05-manual-loss")
        key(ord("R"))
        assert read() == initial
        if evidence:
            (evidence / "gui-trace.json").write_text(
                json.dumps(trace, ensure_ascii=False, indent=2), encoding="utf-8"
            )
        print("GUI PASS: mouse play / dynamic intent / manual win and loss / "
              "9-step solver replay / identical restart")
    finally:
        if hwnd and proc.poll() is None:
            user.PostMessageW(hwnd, 0x0010, 0, 0)
        user.SetCursorPos(position.x, position.y)
        try:
            proc.wait(timeout=4)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait(timeout=4)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("This GUI check requires a Windows desktop session.")
    run(args.game.resolve(), args.evidence)
