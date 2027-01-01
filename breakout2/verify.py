# -*- coding: utf-8 -*-
"""breakout2 验证：首页 / 编辑器 / 游戏中(HUD统计) / 结算。
用 PID 精确定位窗口 + 客户区 DC 截图，避开 GetWindowDC 合成缓存。"""
import ctypes
import ctypes.wintypes as wt
import os
import subprocess
import time
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "breakout.exe")

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
CB = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
for fn, argtypes, restype in [
    (user32.EnumWindows, [CB, wt.LPARAM], wt.BOOL),
    (user32.GetWindowThreadProcessId, [wt.HWND, ctypes.POINTER(wt.DWORD)], wt.DWORD),
    (user32.GetClassNameW, [wt.HWND, wt.LPWSTR, ctypes.c_int], ctypes.c_int),
    (user32.GetClientRect, [wt.HWND, ctypes.POINTER(wt.RECT)], wt.BOOL),
    (user32.GetDC, [wt.HWND], wt.HDC),
    (user32.ReleaseDC, [wt.HWND, wt.HDC], ctypes.c_int),
    (user32.SetForegroundWindow, [wt.HWND], wt.BOOL),
    (user32.PostMessageW, [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM], wt.BOOL),
    (user32.keybd_event, [wt.BYTE, wt.BYTE, wt.DWORD, ctypes.c_void_p], None),
    (user32.SetCursorPos, [ctypes.c_int, ctypes.c_int], wt.BOOL),
    (user32.ClientToScreen, [wt.HWND, ctypes.POINTER(wt.POINT)], wt.BOOL),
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
VK = {'DOWN': 0x28, 'UP': 0x26, 'ENTER': 0x0D, 'ESC': 0x1B,
      'SPACE': 0x20, 'N': 0x4E, 'M': 0x4D, 'R': 0x52}


def key(k):
    user32.keybd_event(VK[k], 0, 0, None)
    time.sleep(0.03)
    user32.keybd_event(VK[k], 0, KEYUP, None)
    time.sleep(0.15)


def find_window(pid):
    found = [0]

    def cb(h, l):
        cls = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(h, cls, 64)
        if cls.value == "BreakoutGDI":
            p = wt.DWORD()
            user32.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == pid:
                found[0] = h
                return False
        return True

    for _ in range(60):
        user32.EnumWindows(CB(cb), 0)
        if found[0]:
            return found[0]
        time.sleep(0.1)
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


proc = subprocess.Popen([EXE], cwd=HERE)
try:
    hwnd = find_window(proc.pid)
    if not hwnd:
        raise RuntimeError("窗口未出现 (pid=%d)" % proc.pid)
    time.sleep(0.6)
    user32.SetForegroundWindow(hwnd)
    time.sleep(0.2)

    capture(hwnd, "shot2_menu.png")        # 首页：12关 + 音效开关提示

    key('DOWN')                            # 选「关卡自定义」
    key('ENTER')
    time.sleep(0.3)
    capture(hwnd, "shot2_editor.png")      # 编辑器

    key('ESC')                             # 回首页（默认已选中「开始游戏」）
    time.sleep(0.2)
    key('ENTER')
    time.sleep(0.4)
    key('N')                               # 音效开关（验证不崩溃）
    key('M')                               # 模式切换（验证不崩溃）
    # 把鼠标移到底部中央，让挡板接球
    pt = wt.POINT(0, 0)
    user32.ClientToScreen(hwnd, ctypes.byref(pt))
    user32.SetCursorPos(pt.x + 450, pt.y + 600)
    key('SPACE')                           # 发球
    # 玩一会：中途补发球 + 左右移动鼠标接球，积累统计
    for step in range(10):
        time.sleep(0.6)
        user32.SetCursorPos(pt.x + 200 + (step % 5) * 130, pt.y + 600)
        if step % 3 == 0:
            key('SPACE')
    capture(hwnd, "shot2_game.png")        # 游戏中：统计 HUD

    user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
finally:
    try:
        proc.wait(timeout=4)
    except subprocess.TimeoutExpired:
        proc.kill()
    print("exit code", proc.returncode)
