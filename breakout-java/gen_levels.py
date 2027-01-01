# -*- coding: utf-8 -*-
"""生成高密度贴顶砖块关卡：蓝白交错铺满 75x40，中间按形状挖空。
   输出 levels.txt（保留头部配置，仅替换 BRICK/LEVEL 段）。

   砖块字符：5=蓝砖  6=白银  1=黄  2=绿  3=钢  4=奖励  .=空
"""
import io
import os

HERE = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.join(HERE, "levels.txt")
COLS, ROWS = 75, 40

HEADER = """# ============================================================
#  像素打砖块 · 流畅音效版 配置文件（12 关）
#  每个字符 = 一个像素砖块；改完重开生效；首页编辑器可改并保存
# ============================================================

SCREEN 900 640
GRID 75 40 12 10 0           # 列 行 砖宽 砖高 顶部Y（砖块贴屏幕顶铺满上半屏）
LIVES 3

PADDLE 90 10 620
BALL 4 340

DROP 16

# BRICK 字符 名称 血量 分数 颜色(RRGGBB) 掉落加成(%)
BRICK 1 黄砖 1 10 FFD600 0
BRICK 2 绿砖 1 15 21E621 0
BRICK 3 钢砖 2 30 6B6B8C 0
BRICK 4 奖励砖 1 20 FF8C00 25
BRICK 5 蓝砖 1 12 1B49F5 0
BRICK 6 白银 1 12 E8EEFF 0

# POWER 关键字 名称 权重 持续秒 颜色 字母
POWER EXPAND 加宽挡板 16 12 00C853 E
POWER MULTI  多重球   12  0 00B8D4 M
POWER LASER  单发激光 10 14 F50057 L
POWER LASER3 三向激光  8 14 FF4081 3
POWER LASER5 五向激光  6 14 E040FB 5
POWER LIFE   额外生命  6  0 FF5252 +
POWER SEAL   底部封闭 12 12 18FFFF B
POWER SCORE  得分     12  0 FFD600 $
POWER PLUS3  球数+3    8  0 00E5FF A
POWER MUL3   球数×3    6  0 FF6D00 T
POWER SQ2    球数²     4  0 E1EEF1 2

"""


def blank():
    return [['.' for _ in range(COLS)] for _ in range(ROWS)]


def fill_wall(grid):
    """蓝白交错铺满：按行奇偶，整行蓝或整行白——类似参考图的横条纹。"""
    for r in range(ROWS):
        ch = '5' if (r % 2 == 0) else '6'
        for c in range(COLS):
            grid[r][c] = ch


def carve_rect(grid, r0, r1, c0, c1):
    for r in range(max(0, r0), min(ROWS, r1 + 1)):
        for c in range(max(0, c0), min(COLS, c1 + 1)):
            grid[r][c] = '.'


def carve_ellipse(grid, cr, cc, ar, ac):
    for r in range(ROWS):
        for c in range(COLS):
            if ((r - cr) / ar) ** 2 + ((c - cc) / ac) ** 2 <= 1:
                grid[r][c] = '.'


def carve_diamond(grid, cr, cc, rad):
    for r in range(ROWS):
        for c in range(COLS):
            if abs(r - cr) + abs(c - cc) <= rad:
                grid[r][c] = '.'


def carve_border_ring(grid, r0, r1, c0, c1, ch='5'):
    """在空白区里画一个空心方框。"""
    for c in range(c0, c1 + 1):
        grid[r0][c] = ch
        grid[r1][c] = ch
    for r in range(r0, r1 + 1):
        grid[r][c0] = ch
        grid[r][c1] = ch


def level_01():
    # 参考图：中央偏左一个大矩形空洞
    g = blank(); fill_wall(g)
    carve_rect(g, 10, 21, 30, 51)
    return g


def level_02():
    g = blank(); fill_wall(g)
    carve_ellipse(g, 15, 37, 8, 15)
    return g


def level_03():
    g = blank(); fill_wall(g)
    carve_diamond(g, 16, 37, 13)
    return g


def level_04():
    g = blank(); fill_wall(g)
    carve_rect(g, 8, 25, 26, 49)
    carve_border_ring(g, 8, 25, 26, 49, '5')
    return g


def level_05():
    g = blank(); fill_wall(g)
    carve_rect(g, 6, 33, 34, 41)   # 竖条缝
    return g


def level_06():
    g = blank(); fill_wall(g)
    carve_rect(g, 18, 33, 10, 65)  # 底部横条空
    return g


def level_07():
    g = blank(); fill_wall(g)
    carve_ellipse(g, 14, 20, 7, 10)
    carve_ellipse(g, 14, 55, 7, 10)
    return g


def level_08():
    g = blank(); fill_wall(g)
    carve_rect(g, 4, 14, 28, 47)
    carve_rect(g, 22, 32, 28, 47)
    return g


def level_09():
    g = blank(); fill_wall(g)
    for r in range(ROWS):
        for c in range(COLS):
            if (c // 8) % 2 == 0 and r >= 12:
                grid_cell = '.'
                g[r][c] = grid_cell
    return g


def level_10():
    g = blank(); fill_wall(g)
    carve_diamond(g, 20, 37, 18)
    return g


def level_11():
    g = blank(); fill_wall(g)
    carve_rect(g, 12, 27, 18, 57)
    carve_ellipse(g, 19, 37, 5, 12)
    return g


def level_12():
    g = blank(); fill_wall(g)
    # 阶梯
    for k in range(6):
        carve_rect(g, 6 + k * 4, 9 + k * 4, 10 + k * 9, 24 + k * 9)
    return g


LEVELS = [
    ("01 · 参考布局", level_01),
    ("02 · 椭圆", level_02),
    ("03 · 菱形", level_03),
    ("04 · 空心方框", level_04),
    ("05 · 竖缝", level_05),
    ("06 · 横带", level_06),
    ("07 · 双圆", level_07),
    ("08 · 双矩形", level_08),
    ("09 · 条纹", level_09),
    ("10 · 大菱形", level_10),
    ("11 · 框中圆", level_11),
    ("12 · 阶梯", level_12),
]


def main():
    out = [HEADER]
    for name, fn in LEVELS:
        grid = fn()
        out.append("LEVEL " + name + "\n")
        for row in grid:
            out.append("".join(row) + "\n")
        out.append("END\n")
    with io.open(PATH, "w", encoding="utf-8") as f:
        f.write("".join(out))
    print("generated", PATH, "levels=", len(LEVELS), "grid=", COLS, "x", ROWS)


if __name__ == "__main__":
    main()
