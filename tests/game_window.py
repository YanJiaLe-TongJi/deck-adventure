"""Windows input and framebuffer capture for the native game regression checks."""
from contextlib import contextmanager
import ctypes
from ctypes import wintypes
from types import SimpleNamespace
import subprocess
import time


def until(fetch, predicate, timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = fetch()
        if predicate(value):
            return value
        time.sleep(0.04)
    raise AssertionError(f"GUI timeout. Last observation: {value!r}")


@contextmanager
def game_window(executable, evidence=None, arguments=(), env=None):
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
    proc = subprocess.Popen([str(executable), *arguments], cwd=executable.parent, env=env)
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
            _, _, w, h = bounds()
            scale = min(w / 640, h / 360)
            cx = round((w - 640 * scale) / 2 + x * scale)
            cy = round((h - 360 * scale) / 2 + (360 - y) * scale)
            packed = cx | (cy << 16)
            assert user.PostMessageW(hwnd, 0x0200, 0, packed)
            assert user.PostMessageW(hwnd, 0x0201, 1, packed)
            time.sleep(0.04)
            # GLFW uses its latest cursor callback for the button release position.
            assert user.PostMessageW(hwnd, 0x0200, 1, packed)
            assert user.PostMessageW(hwnd, 0x0202, 0, packed)
            try:
                return until(read, lambda s: s != before)
            except AssertionError as exc:
                raise AssertionError(
                    f"Click at design ({x}, {y}), client ({cx}, {cy}) in {w}x{h} timed out. "
                    f"Before: {before!r}. After: {read()!r}"
                ) from exc

        yield SimpleNamespace(hwnd=hwnd, bounds=bounds, read=read, key=key, click=click,
                              screenshot=screenshot, observe=observe, trace=trace)
    finally:
        if hwnd and proc.poll() is None:
            user.PostMessageW(hwnd, 0x0010, 0, 0)
        try:
            proc.wait(timeout=4)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait(timeout=4)
