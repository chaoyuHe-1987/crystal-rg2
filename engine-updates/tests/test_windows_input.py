"""Exercise native console keystrokes and the F2 editor against the same RG2 window."""
import ctypes as ct
import json
import re
from ctypes import wintypes as w
from pathlib import Path
import subprocess
import sys
import time

kernel = ct.WinDLL("kernel32", use_last_error=True)
user = ct.WinDLL("user32", use_last_error=True)


def function(dll, name, result, *args):
    fn = getattr(dll, name)
    fn.argtypes, fn.restype = args, result
    return fn


class KeyEvent(ct.Structure):
    _fields_ = [("down", w.BOOL), ("repeat", w.WORD), ("virtual", w.WORD),
                ("scan", w.WORD), ("char", w.WCHAR), ("state", w.DWORD)]


class InputRecord(ct.Structure):
    _fields_ = [("kind", w.WORD), ("event", KeyEvent)]


class GuiThreadInfo(ct.Structure):
    _fields_ = [("size", w.DWORD), ("flags", w.DWORD)] + [
        (name, w.HWND) for name in ("active", "focus", "capture", "menu", "move", "caret")
    ] + [("rect", w.RECT)]


window_callback = ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
enum_windows = function(user, "EnumWindows", w.BOOL, window_callback, w.LPARAM)
window_thread = function(user, "GetWindowThreadProcessId", w.DWORD, w.HWND, ct.POINTER(w.DWORD))
visible = function(user, "IsWindowVisible", w.BOOL, w.HWND)
window_title = function(user, "GetWindowTextW", ct.c_int, w.HWND, w.LPWSTR, ct.c_int)
get_item = function(user, "GetDlgItem", w.HWND, w.HWND, ct.c_int)
thread_info = function(user, "GetGUIThreadInfo", w.BOOL, w.DWORD, ct.POINTER(GuiThreadInfo))
post = function(user, "PostMessageW", w.BOOL, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
send = function(user, "SendMessageW", w.LPARAM, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
create_file = function(kernel, "CreateFileW", w.HANDLE, w.LPCWSTR, w.DWORD, w.DWORD,
                       w.LPVOID, w.DWORD, w.DWORD, w.HANDLE)
write_input = function(kernel, "WriteConsoleInputW", w.BOOL, w.HANDLE,
                       ct.POINTER(InputRecord), w.DWORD, ct.POINTER(w.DWORD))
vk_for = function(user, "VkKeyScanW", ct.c_short, w.WCHAR)
scan_for = function(user, "MapVirtualKeyW", w.UINT, w.UINT, w.UINT)


def type_line(handle, line):
    events = []
    for ch in line + "\r":
        key = vk_for(ch) & 255
        for down in (True, False):
            events.append(InputRecord(1, KeyEvent(down, 1, key, scan_for(key, 0), ch, 0)))
    written = w.DWORD()
    assert write_input(handle, (InputRecord * len(events))(*events), len(events), ct.byref(written))
    assert written.value == len(events)


def find_window(pid, dialog=False, caption=None):
    found = []

    @window_callback
    def visit(hwnd, unused):
        owner = w.DWORD()
        window_thread(hwnd, ct.byref(owner))
        if owner.value == pid and visible(hwnd):
            title = ct.create_unicode_buffer(256)
            window_title(hwnd, title, len(title))
            if caption is not None:
                matches = title.value == caption
            elif dialog:
                matches = get_item(hwnd, 1001)
            else:
                matches = title.value.startswith("RG2 ")
            if matches:
                found.append(hwnd)
        return True

    enum_windows(visit, 0)
    return found[0] if found else None


def until(proc, predicate, detail):
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        if proc.poll() is not None:
            break
        time.sleep(0.04)
    raise AssertionError(detail)


def atom_count(path):
    if path.exists():
        fields = path.read_text().splitlines()
        if len(fields) >= 8:
            return sum(map(int, fields[6].split()))
    return None


def exercise(exe):
    root = exe.parent
    # Give this test its own real console input buffer even when CI redirects I/O.
    kernel.FreeConsole()
    if not kernel.AllocConsole():
        raise ct.WinError(ct.get_last_error())
    handle = create_file("CONIN$", 0xC0000000, 3, None, 3, 0, None)
    assert handle not in (None, w.HANDLE(-1).value)
    en = json.loads((root / "manifest.json").read_text(encoding="utf-8"))["language"] == "en"
    log = root / "keyboard-test.log"
    try:
        with open("CONIN$", "rb", buffering=0) as keyboard, log.open("wb", buffering=0) as output:
            scenarios = ["commands", "close"] + (["shortcuts"] if en else [])
            for scenario in scenarios:
                proc = subprocess.Popen([exe], cwd=root, stdin=keyboard, stdout=output, stderr=output)
                try:
                    window = until(proc, lambda: find_window(proc.pid), "Viewer did not open")
                    until(proc, lambda: b"rg2> " in log.read_bytes(),
                          "Missing interactive prompt")
                    if scenario == "shortcuts":
                        # Inspect the actual native modal dialog in a dedicated viewer session.
                        assert post(window, 0x0100, 0x70, 1)
                        box = until(proc, lambda: find_window(proc.pid, caption="RG2 keyboard and mouse"),
                                    "English keyboard and mouse help")
                        labels = []
                        @window_callback
                        def read_child(hwnd, unused):
                            label = ct.create_unicode_buffer(4096)
                            send(hwnd, 0x000D, len(label), ct.addressof(label))  # WM_GETTEXT
                            labels.append(label.value)
                            return True
                        enum_children = function(user, "EnumChildWindows", w.BOOL, w.HWND, window_callback, w.LPARAM)
                        enum_children(box, read_child, 0)
                        assert any("F2 opens the command box" in label for label in labels), labels
                        assert not re.search(r"[\u3400-\u9fff]", " ".join(labels))
                        post(box, 0x0010, 0, 0)  # Close the shortcut sheet after reading its labels.
                        continue
                    if scenario == "close":
                        assert post(window, 0x0010, 0, 0)  # WM_CLOSE with a pending console read
                    else:
                        for command, marker in [
                            ("help", "Graphics window commands" if en else "图形窗口命令"),
                            ("view help", "View commands" if en else "可用的view命令"),
                            ("traj help", "Trajectory commands" if en else "可用traj命令"),
                            ("fscell -help", "enumerate supercells" if en else "搜索所有非等价超胞"),
                        ]:
                            type_line(handle, command)
                            until(proc, lambda: marker.encode() in log.read_bytes(), command)
                        type_line(handle, "load examples/graphyne/graphene.vaspx\b; save keyboard.vasp")
                        until(proc, lambda: atom_count(root / "keyboard.vasp") == 2, "Console input/backspace")
                        assert post(window, 0x0100, 0x71, 1)  # F2
                        dialog = until(proc, lambda: find_window(proc.pid, True), "F2 dialog")
                        edit = get_item(dialog, 1001)
                        info = GuiThreadInfo()
                        info.size = ct.sizeof(info)
                        def focused():
                            return thread_info(window_thread(dialog, None), ct.byref(info)) and info.focus == edit
                        until(proc, focused, "F2 did not focus the input field")
                        for ch in "scell 2 1 1; save from-f2.vasp":
                            send(edit, 0x0102, ord(ch), 1)  # WM_CHAR, replacing the selected command
                        assert post(edit, 0x0100, 13, 1)  # Enter submits the dialog
                        until(proc, lambda: atom_count(root / "from-f2.vasp") == 4, "F2 submit")
                        type_line(handle, "save shared-state.vasp")
                        until(proc, lambda: atom_count(root / "shared-state.vasp") == 4, "Shared viewer state")
                        type_line(handle, "exit")
                    assert proc.wait(timeout=10) == 0
                finally:
                    if proc.poll() is None:
                        proc.kill()
                        proc.wait()
    except Exception:
        print(log.read_bytes().decode("utf-8", errors="replace")[-4000:], file=sys.stderr, flush=True)
        raise
    finally:
        function(kernel, "CloseHandle", w.BOOL, w.HANDLE)(handle)
        kernel.FreeConsole()
    if en:
        assert not re.search(r"[\u3400-\u9fff]", log.read_text(encoding="utf-8"))
    print("PASS: localized viewer/trajectory/supercell help, keyboard entry, backspace, F2 edit and Enter, shared 2-to-4-atom structure, exit and window close")


if __name__ == "__main__":
    exercise(Path(sys.argv[1]).resolve())
