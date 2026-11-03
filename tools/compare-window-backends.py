"""Compare isolated Windows builds without on-screen windows, browsers or player saves.

Each executable must have its own adjacent Assets, Shaders and runtime DLLs.
The live-loop probe uses the nonpersistent village preview and closes only its own PID.
"""
import argparse
import csv
import ctypes
from ctypes import wintypes
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess
import time


def summarize(values):
    values = sorted(values)
    return {"median": statistics.median(values),
            "p95": values[int((len(values) - 1) * .95)], "max": max(values)}


def startup():
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = 0
    return info


def profile(exe, output):
    capture = output.with_suffix(".csv")
    with output.with_suffix(".log").open("w", encoding="utf-8") as log:
        subprocess.run([str(exe), "--hidden", "--no-open-monitor", "--seed", "911",
                        "--perf-test", str(capture)], cwd=exe.parent, stdout=log,
                       stderr=subprocess.STDOUT, startupinfo=startup(),
                       creationflags=subprocess.CREATE_NO_WINDOW, check=True, timeout=90)
    rows = list(csv.DictReader(capture.open(encoding="utf-8")))
    assert len(rows) == 960, "Incomplete performance capture"
    return {"sha256": hashlib.sha256(capture.read_bytes()).hexdigest(),
            "phases": {phase: {column: summarize([float(r[column]) for r in rows
                                                   if r["phase"] == phase])
                               for column in ["total_ms", "draw_cpu_ms", "gpu_ms", "draw_calls",
                                              "static_upload_bytes", "model_calls"]}
                       for phase in ["town", "travel"]}}


def owned_window(pid):
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
    found = []

    @callback_type
    def visit(hwnd, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        title = ctypes.create_unicode_buffer(256)
        user32.GetWindowTextW(hwnd, title, len(title))
        if owner.value == pid and title.value.startswith("The Last Lantern |"):
            found.append(hwnd)
        return True

    user32.EnumWindows(visit, 0)
    return found[0] if found else None


def show_offscreen(hwnd):
    # FreeGLUT suppresses redisplay while hidden. Both probes must be mapped to render.
    # Keep the existing -32000 position and prevent activation/taskbar entries.
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    user32.GetWindowLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int]
    user32.GetWindowLongPtrW.restype = ctypes.c_ssize_t
    user32.SetWindowLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_ssize_t]
    user32.SetWindowLongPtrW.restype = ctypes.c_ssize_t
    user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
    style = user32.GetWindowLongPtrW(hwnd, -20)
    user32.SetWindowLongPtrW(hwnd, -20, (style | 0x08000080) & ~0x00040000)
    user32.ShowWindow(hwnd, 4)  # SW_SHOWNOACTIVATE


def close_owned_window(pid):
    hwnd = owned_window(pid)
    if hwnd is None:
        return False
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    return bool(user32.PostMessageW(hwnd, 0x0010, 0, 0))  # WM_CLOSE for this game's main window.


def live_loop(exe, output, seconds):
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
    with output.open("w", encoding="utf-8") as log:
        process = subprocess.Popen([str(exe), "--hidden", "--village", "--monitor-port", "0",
                                    "--no-open-monitor", "--seed", "911"], cwd=exe.parent,
                                   stdout=log, stderr=subprocess.STDOUT, startupinfo=startup(),
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        handle = kernel.OpenProcess(0x1000, False, process.pid)
        try:
            for _ in range(100):
                hwnd = owned_window(process.pid)
                if hwnd is not None:
                    break
                time.sleep(.05)
            if hwnd is None:
                raise RuntimeError("No owned game window")
            show_offscreen(hwnd)
            time.sleep(seconds)
            if process.poll() is not None:
                raise RuntimeError("Live loop exited early")
            times = [wintypes.FILETIME() for _ in range(4)]
            if not handle or not kernel.GetProcessTimes(handle, *(ctypes.byref(t) for t in times)):
                raise ctypes.WinError(ctypes.get_last_error())
            cpu = sum((t.dwHighDateTime << 32) | t.dwLowDateTime for t in times[2:]) / 1e7
            if not close_owned_window(process.pid):
                raise RuntimeError("No owned window to close")
            exit_code = process.wait(timeout=15)
        finally:
            if handle:
                kernel.CloseHandle(handle)
            if process.poll() is None:
                process.terminate()  # Only the process launched above, on test failure.
                process.wait(timeout=10)
    lines = output.read_text(encoding="utf-8", errors="replace").splitlines()
    samples = [dict((k, float(v)) for k, v in re.findall(
        r"(FPS|frame_p95_ms|frame_max_ms)=([0-9.]+)", line)) for line in lines if "[PERF]" in line]
    samples = samples[2:]  # Skip startup and the first two one-second windows.
    if not samples:
        raise RuntimeError("No steady live-loop telemetry")
    return {"seconds": seconds, "shutdown_exit_code": exit_code,
            "one_core_cpu_percent_including_startup": cpu / seconds * 100,
            "steady_one_second_samples": len(samples),
            **{key: summarize([s[key] for s in samples]) for key in samples[0]}}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--before", type=Path, required=True)
    parser.add_argument("--after", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--seconds", type=float, default=12)
    args = parser.parse_args()
    args.output = args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    result = {"conditions": "Sequential ABBA; Release x64, seed 911, 1600x900. "
                            "GPU/render test uses glFinish; live loop uses real update/draw/swap/wait. "
                            "Live windows are mapped offscreen without activation or taskbar entries "
                            "because FreeGLUT suppresses hidden redisplay. This is not a physical "
                            "display latency measurement.",
              "before": {"profiles": [], "live": []}, "after": {"profiles": [], "live": []}}
    for index, label in enumerate(["before", "after", "after", "before"]):
        exe = getattr(args, label).resolve()
        result[label]["profiles"].append(profile(exe, args.output / f"{label}-profile-{index}"))
    for index, label in enumerate(["before", "after", "after", "before"]):
        exe = getattr(args, label).resolve()
        result[label]["live"].append(live_loop(exe, args.output / f"{label}-live-{index}.log",
                                               args.seconds))
        if label == "after" and result[label]["live"][-1]["shutdown_exit_code"] != 0:
            raise RuntimeError("New backend failed to shut down normally")
    (args.output / "comparison.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
