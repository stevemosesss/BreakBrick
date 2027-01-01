# -*- coding: utf-8 -*-
"""Java 版截图验证：首页 / 游戏中。用 PID 定位窗口 + 客户区 DC 截图。"""
import ctypes
import ctypes.wintypes as wt
import os
import subprocess
import time
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
JAVA = r"E:\computer_major\java2\jdk17\bin\java.exe"

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
CB = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
for fn, argtypes, restype in [
    (user32.EnumWindows, [CB, wt.LPARAM], wt.BOOL),
    (user32.GetWindowThreadProcessId, [wt.HWND, ctypes.POINTER(wt.DWORD)], wt.DWORD),
    (user32.GetClientRect, [wt.HWND, ctypes.POINTER(wt.RECT)], wt.BOOL),
    (user32.GetDC, [wt.HWND], wt.HDC),
    (user32.ReleaseDC, [wt.HWND, wt.HDC], ctypes.c_int),
    (user32.SetForegroundWindow, [wt.HWND], wt.BOOL),
    (user32.PostMessageW, [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM], wt.BOOL),
    (user32.keybd_event, [wt.BYTE, wt.BYTE, wt.DWORD, ctypes.c_void_p], None),
    (gdi32.CreateCompatibleDC, [wt.HDC], wt.HDC),
    (gdi32.CreateCompatibleBitmap, [wt.HDC, ctypes.c_int, ctypes.c_int], wt.HBITMAP),
    (gdi32.SelectObject, [wt.HDC, wt.HGDIOBJ], wt.HGDIOBJ),
    (gdi32.BitBlt, [wt.HDC, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                    ctypes.c_int, wt.HDC, ctypes.c_int, ctypes.c_int, wt.DWORD], wt.BOOL),
    (gdi32.DeleteObject, [wt.HGDIOBJ], wt.BOOL),
    (gdi32.DeleteDC, [wt.HDC], wt.BOOL),
    (gdi32.GetDIBits, [wt.HDC, wt.HBITMAP, wt.UINT, wt.UINT,
                       ctypes.c_void_p, ctypes.c_void_p, wt.UINT], ctypes.c_int),
]:
    fn.argtypes = argtypes
    fn.restype = restype

SRCCOPY, WM_CLOSE, KEYUP = 0x00CC0020, 0x0010, 0x0002


def key(vk):
    user32.keybd_event(vk, 0, 0, None)
    time.sleep(0.05)
    user32.keybd_event(vk, 0, KEYUP, None)
    time.sleep(0.2)


def find_window(pid):
    found = [0]

    def cb(h, l):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid:
            r = wt.RECT()
            user32.GetClientRect(h, ctypes.byref(r))
            if r.right - r.left > 400 and r.bottom - r.top > 300:
                found[0] = h
                return False
        return True

    for _ in range(80):
        user32.EnumWindows(CB(cb), 0)
        if found[0]:
            return found[0]
        time.sleep(0.15)
    return 0


def capture(hwnd, name):
    r = wt.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(r))
    w, h = r.right - r.left, r.bottom - r.top
    hdc = user32.GetDC(hwnd)
    mem = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mem, bmp)
    gdi32.BitBlt(mem, 0, 0, w, h, hdc, 0, 0, SRCCOPY)

    class BI(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", ctypes.c_long),
                    ("biHeight", ctypes.c_long), ("biPlanes", wt.WORD),
                    ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                    ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", ctypes.c_long),
                    ("biYPelsPerMeter", ctypes.c_long), ("biClrUsed", wt.DWORD),
                    ("biClrImportant", wt.DWORD)]

    bi = BI()
    bi.biSize = ctypes.sizeof(BI); bi.biWidth = w; bi.biHeight = -h
    bi.biPlanes = 1; bi.biBitCount = 32
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mem, bmp, 0, h, buf, ctypes.byref(bi), 0)
    img = Image.frombuffer("RGBA", (w, h), buf.raw, "raw", "BGRA", 0, 1)
    p = os.path.join(HERE, name)
    img.convert("RGB").save(p)
    print("saved", p, w, "x", h)
    gdi32.DeleteObject(bmp); gdi32.DeleteDC(mem); user32.ReleaseDC(hwnd, hdc)


mode = "free" if "--free" in os.sys.argv else ""
proc = subprocess.Popen([JAVA, "-Dfile.encoding=UTF-8", "BreakoutApp", mode] if mode
                        else [JAVA, "-Dfile.encoding=UTF-8", "BreakoutApp"],
                        cwd=OUT)
try:
    hwnd = find_window(proc.pid)
    if not hwnd:
        raise RuntimeError("窗口未出现 (pid=%d)" % proc.pid)
    time.sleep(0.8)
    user32.SetForegroundWindow(hwnd)
    time.sleep(0.3)

    name_suffix = "_2d" if mode else ""
    capture(hwnd, "shot_java_menu%s.png" % name_suffix)

    key(0x0D)  # ENTER 开始游戏
    time.sleep(0.4)
    key(0x20)  # SPACE 发球
    time.sleep(2.0)
    capture(hwnd, "shot_java_game%s.png" % name_suffix)

    user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
finally:
    try:
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
    print("exit code", proc.returncode)
