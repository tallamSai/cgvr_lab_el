"""Optional Release/Debug acceptance test. Sends input only to a test game it launches."""

import argparse
import ctypes as c
from ctypes import wintypes as w
import math
from pathlib import Path
import re
import subprocess
import time

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("config", choices=["Debug", "Release"])
parser.add_argument(
    "--overlay-only",
    action="store_true",
    help="Check Debug widget ownership, mouse look and forward movement",
)
args = parser.parse_args()
if args.overlay_only and args.config != "Debug":
    parser.error("--overlay-only requires Debug")
api = c.WinDLL("user32", use_last_error=True)
api.SetProcessDpiAwarenessContext(c.c_void_p(-4))
api.GetForegroundWindow.restype = w.HWND
api.SetForegroundWindow.argtypes = [w.HWND]
api.FindWindowW.argtypes = [w.LPCWSTR, w.LPCWSTR]
api.FindWindowW.restype = w.HWND
api.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
api.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
api.ShowWindow.argtypes = [w.HWND, c.c_int]
api.GetClientRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
api.ClientToScreen.argtypes = [w.HWND, c.POINTER(w.POINT)]
output_dir = root / "build" / "pacing"
output_dir.mkdir(parents=True, exist_ok=True)
log = output_dir / f"input-{args.config}.log"
records = []
original_cursor = w.POINT()
api.GetCursorPos(c.byref(original_cursor))


def wait_until(test, seconds=8):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        result = test()
        if result:
            return result
        time.sleep(0.04)
    raise RuntimeError("Timed out waiting for " + test.__name__)


def owned_window():
    pid = w.DWORD()
    for title in ("REALITY SHIFT | Asset inspection", "REALITY SHIFT"):
        window = api.FindWindowW(None, title)
        if window:
            api.GetWindowThreadProcessId(window, c.byref(pid))
            if pid.value == proc.pid:
                return window
    return None


def client_size():
    rect = w.RECT()
    if not api.GetClientRect(hwnd, c.byref(rect)):
        raise RuntimeError("Cannot read test window size")
    return rect.right - rect.left, rect.bottom - rect.top


def window_key(code, down):
    scan = api.MapVirtualKeyW(code, 0)
    bits = 1 | (scan << 16) | (0 if down else 3 << 30)
    if not api.PostMessageW(hwnd, 0x100 if down else 0x101, code, bits):
        raise RuntimeError("Key message failed")


def tap(code, hold=0.12):
    key(code, True)
    time.sleep(hold)
    key(code, False)
    time.sleep(0.12)


def snapshot(label):
    count = len(records)
    tap(0x7B)

    def got_snapshot():
        lines = [
            v
            for v in log.read_text(errors="replace").splitlines()
            if v.startswith("capture=")
        ]
        return lines[count] if len(lines) > count else None

    line = wait_until(got_snapshot)
    m = re.search(
        r" camera=\(([^)]+)\) yaw=([\d.-]+) pitch=([\d.-]+) captured=(\d) raw=(\d) fly=(\d) ui_mouse=(\d) ui_keys=(\d)",
        line,
    )
    if not m:
        raise ValueError(line)
    row = dict(
        position=tuple(map(float, m[1].split(","))),
        yaw=float(m[2]),
        pitch=float(m[3]),
        captured=int(m[4]),
        raw=int(m[5]),
        fly=int(m[6]),
        ui_mouse=int(m[7]),
        ui_keys=int(m[8]),
    )
    print(label, row, flush=True)
    records.append(row)
    return row


class MouseInput(c.Structure):
    _fields_ = [
        ("dx", w.LONG),
        ("dy", w.LONG),
        ("data", w.DWORD),
        ("flags", w.DWORD),
        ("time", w.DWORD),
        ("extra", c.c_size_t),
    ]


class KeyboardInput(c.Structure):
    _fields_ = [
        ("vk", w.WORD),
        ("scan", w.WORD),
        ("flags", w.DWORD),
        ("time", w.DWORD),
        ("extra", c.c_size_t),
    ]


class InputValue(c.Union):
    _fields_ = [("mouse", MouseInput), ("keyboard", KeyboardInput)]


class Input(c.Structure):
    _fields_ = [("type", w.DWORD), ("v", InputValue)]


def send(packet):
    if api.GetForegroundWindow() != hwnd:
        raise RuntimeError("Input test requires the game to have keyboard focus")
    if api.SendInput(1, c.byref(packet), c.sizeof(packet)) != 1:
        raise RuntimeError("Windows rejected input")


def key(code, down):
    value = InputValue(
        keyboard=KeyboardInput(
            code, api.MapVirtualKeyW(code, 0), 0 if down else 2, 0, 0
        )
    )
    send(Input(1, value))


def focus():
    if api.GetForegroundWindow() == hwnd:
        return
    self_thread = c.windll.kernel32.GetCurrentThreadId()
    target = api.GetWindowThreadProcessId(hwnd, None)
    def focus_game():
        if api.GetForegroundWindow() == hwnd:
            return True
        current = api.GetWindowThreadProcessId(api.GetForegroundWindow(), None)
        joined = [t for t in {current, target} if t and t != self_thread
                  and api.AttachThreadInput(self_thread, t, True)]
        try:
            api.BringWindowToTop(hwnd)
            api.SetForegroundWindow(hwnd)
            api.SetFocus(hwnd)
        finally:
            for t in reversed(joined):
                api.AttachThreadInput(self_thread, t, False)
        return api.GetForegroundWindow() == hwnd
    wait_until(focus_game)


def move_mouse(dx, dy):
    send(Input(0, InputValue(mouse=MouseInput(dx, dy, 0, 1, 0, 0))))
    time.sleep(0.15)


def activate_debug_slider():
    # Default ImGui layout, client pixel coordinates at its default font scale.
    for y in [291, 289, 295, 275, 308]:
        focus()
        point = w.POINT(165, y)
        api.ClientToScreen(hwnd, c.byref(point))
        api.SetCursorPos(point.x, point.y)
        time.sleep(0.12)
        key(0x11, True)
        time.sleep(0.08)
        send(Input(0, InputValue(mouse=MouseInput(0, 0, 0, 2, 0, 0))))
        time.sleep(0.10)
        send(Input(0, InputValue(mouse=MouseInput(0, 0, 0, 4, 0, 0))))
        key(0x11, False)
        row = snapshot("editing")
        if row["ui_keys"] and row["ui_mouse"]:
            return
    raise RuntimeError("Could not activate the cap editor")


with log.open("w") as sink:
    proc = subprocess.Popen(
        [
            root / "build" / args.config / "RealityShift.exe",
            "--camera-input-test",
            "--width",
            "1000",
            "--height",
            "720",
            "--warmup",
            "4",
            "--no-vsync",
            "--cap",
            "120",
        ],
        stdout=sink,
        stderr=subprocess.STDOUT,
    )
    try:
        hwnd = wait_until(owned_window, 15)
        wait_until(lambda: "level=foundation" in log.read_text(errors="replace"), 18)
        focus()
        free = snapshot("initial")
        assert not free["captured"] and free["fly"]
        if args.config == "Debug":
            activate_debug_slider()
        tap(0x09)
        captured = snapshot("capture")
        assert (
            captured["captured"]
            and captured["raw"]
            and not captured["ui_mouse"]
            and not captured["ui_keys"]
        )
        move_mouse(600, -400)
        looked = snapshot("look")
        assert (
            looked["yaw"] > captured["yaw"] + 1
            and looked["pitch"] > captured["pitch"] + 1
        )
        previous = looked
        if args.overlay_only:
            tap(ord("W"), 0.4)
            moved = snapshot("forward from widget")
            assert math.dist(looked["position"], moved["position"]) > 0.4
            tap(0x09)
            assert not snapshot("explicit release")["captured"]
            activate_debug_slider()
        else:
            for letter in (*"WSADR", "Left Ctrl"):
                yaw = math.radians(previous["yaw"])
                axis = {
                    "W": (math.cos(yaw), 0, math.sin(yaw)),
                    "S": (-math.cos(yaw), 0, -math.sin(yaw)),
                    "A": (math.sin(yaw), 0, -math.cos(yaw)),
                    "D": (-math.sin(yaw), 0, math.cos(yaw)),
                    "R": (0, 1, 0),
                    "Left Ctrl": (0, -1, 0),
                }[letter]
                tap(0xA2 if letter == "Left Ctrl" else ord(letter), 0.40)
                current = snapshot(letter)
                projected = sum(
                    (b - a) * direction
                    for a, b, direction in zip(
                        previous["position"], current["position"], axis
                    )
                )
                assert projected > 0.4, (letter, projected)
                previous = current
            key(0xA0, True)  # VK_LSHIFT
            try:
                tap(ord("D"), 0.40)
            finally:
                key(0xA0, False)
            sprint = snapshot("sprint")
            assert math.dist(sprint["position"], previous["position"]) > 1.7
            previous = sprint
            tap(ord("G"))
            time.sleep(.8)  # Let the capsule settle after flying.
            grounded=snapshot("grounded")
            tap(ord("R"), 0.30)
            walk = snapshot("walk")
            assert (
                not walk["fly"]
                and abs(walk["position"][1] - grounded["position"][1]) < 0.005
            )
            window_key(ord("W"), True)
            time.sleep(0.2)
            api.ShowWindow(hwnd, 6)
            wait_until(lambda: api.IsIconic(hwnd))
            time.sleep(0.25)
            window_key(ord("W"), False)
            api.ShowWindow(hwnd, 9)
            focus()
            time.sleep(.35)  # Walking velocity decelerates after focus loss.
            restored = snapshot("restore")
            assert not restored["captured"] and not restored["raw"]
            tap(ord("W"), 0.35)
            still = snapshot("free movement suppressed")
            assert math.dist(still["position"], restored["position"]) < 0.005
            tap(0x09)
            tap(ord("W"), 0.40)
            recaptured = snapshot("recaptured")
            assert (
                recaptured["captured"]
                and recaptured["raw"]
                and math.dist(still["position"], recaptured["position"]) > 0.4
            )
            tap(0x09)
            assert not snapshot("explicit release")["captured"]
            windowed = client_size()
            tap(0x7A)  # F11
            wait_until(lambda: client_size() != windowed)
            fullscreen = client_size()
            tap(0x7A)
            wait_until(lambda: client_size() == windowed)
            print("F11", windowed, fullscreen, client_size(), flush=True)
        api.PostMessageW(hwnd, 0x10, 0, 0)  # WM_CLOSE; Escape opens Pause.
        assert proc.wait(timeout=10) == 0
        print("PASS", args.config, flush=True)
    finally:
        if proc.poll() is None:
            h = owned_window()
            if h:
                api.PostMessageW(h, 0x10, 0, 0)
            try:
                proc.wait(timeout=4)
            except subprocess.TimeoutExpired:
                proc.terminate()
        api.SetCursorPos(original_cursor.x, original_cursor.y)
