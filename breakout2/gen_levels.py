# -*- coding: utf-8 -*-
"""生成像素风 levels.txt：把图案画成字符网格，每字符 = 一个像素砖块。
共 12 关，含图案关与难度递增的密集关。"""
import io
import os

COLS, ROWS = 70, 24
HERE = os.path.dirname(os.path.abspath(__file__))


def blank():
    return [['.'] * COLS for _ in range(ROWS)]


def rect(g, x0, y0, x1, y1, ch):
    for y in range(max(0, y0), min(y1 + 1, ROWS)):
        for x in range(max(0, x0), min(x1 + 1, COLS)):
            g[y][x] = ch


def frame(g, x0, y0, x1, y1, ch):
    rect(g, x0, y0, x1, y0, ch)
    rect(g, x0, y1, x1, y1, ch)
    rect(g, x0, y0, x0, y1, ch)
    rect(g, x1, y0, x1, y1, ch)


def put_pattern(g, art, ox, oy, palette=None):
    """把字符画贴到网格；palette 把艺术字符映射到砖块数字。"""
    palette = palette or {}
    for y, row in enumerate(art):
        for x, ch in enumerate(row):
            if ch in ('.', ' '):
                continue
            px, py = ox + x, oy + y
            if 0 <= px < COLS and 0 <= py < ROWS:
                g[py][px] = palette.get(ch, ch)


def rows_to_text(name, grid):
    out = ['', f'LEVEL {name}']
    for r in grid:
        out.append(''.join(r))
    out.append('END')
    return '\n'.join(out)


levels = []

# 1 双塔
g = blank()
frame(g, 4, 1, 65, 15, '3')
rect(g, 6, 2, 27, 5, '1'); rect(g, 6, 7, 27, 10, '2'); rect(g, 6, 12, 27, 14, '1')
rect(g, 42, 2, 63, 5, '2'); rect(g, 42, 7, 63, 10, '1'); rect(g, 42, 12, 63, 14, '2')
levels.append(rows_to_text('01 · 双塔', g))

# 2 笑脸
g = blank()
for y0, y1, x0, x1 in [(2,3,22,47),(4,5,18,51),(6,9,15,54),(10,13,13,56),
                        (14,17,15,54),(18,19,18,51),(20,21,22,47)]:
    rect(g, x0, y0, x1, y1, '1')
rect(g, 22, 8, 26, 10, '3'); rect(g, 43, 8, 47, 10, '3')
for i in range(8):
    rect(g, 25+i, 15-i//2, 27+i, 16-i//2, '2')
    rect(g, 42-i, 15-i//2, 44-i, 16-i//2, '2')
levels.append(rows_to_text('02 · 笑脸', g))

# 3 心形
g = blank()
heart = [
    "  ..11......11..  ", " .1111....1111.. ", "111111111111111. ",
    "11111111111111.. ", "1111111111111... ", " 111111111111... ",
    "  1111111111.... ", "   11111111..... ", "    111111...... ",
    "     1111....... ", "      11........ ",
]
put_pattern(g, heart, 26, 3, {'1': '2'})
rect(g, 10, 18, 59, 18, '3')
levels.append(rows_to_text('03 · 心形', g))

# 4 马赛克
g = blank()
for y in range(1, 16):
    for x in range(6, 64):
        if (x // 5 + y // 3) % 4 == 0:
            continue
        g[y][x] = ['1','2','3','4'][(x // 4 + y // 2) % 4]
levels.append(rows_to_text('04 · 马赛克', g))

# 5 太空侵略者
g = blank()
invader = [
    "..1.......1..", "...1.....1...", "..111111111..", ".11.11111.11.",
    "1111111111111", "1.111111111.1", "1.1.......1.1", "...11...11...",
]
put_pattern(g, invader, 28, 3, {'1': '2'})
rect(g, 8, 16, 61, 16, '1')
levels.append(rows_to_text('05 · 太空侵略者', g))

# 6 俄罗斯方块方阵
g = blank()
tetromino = [
    ".11..", ".11..", ".....", "1111.", ".....", "..11.", ".11..",
]
for oy in (2, 11):
    for ox in (6, 24, 42, 58):
        put_pattern(g, tetromino, ox, oy, {'1': ['1','2','3','4'][(ox//6)%4]})
levels.append(rows_to_text('06 · 方块阵', g))

# 7 像素星星
g = blank()
star = [
    "......1......", ".....111.....", "....11111....", "1111111111111",
    ".11111111111.", "..111111111..", "...1111111...", "..111..111...",
    ".111....111..", "11.......11..",
]
put_pattern(g, star, 28, 2, {'1': '4'})
levels.append(rows_to_text('07 · 星星', g))

# 8 数字 2026
g = blank()
digit = {
 '2': ["11111","....1","11111","1....","11111"],
 '0': ["11111","1...1","1...1","1...1","11111"],
 '6': ["11111","1....","11111","1...1","11111"],
}
for i, ch in enumerate('2026'):
    put_pattern(g, digit[ch], 8 + i * 14, 6, {'1': ['1','2','3','4'][i]})
for x in range(8, 63, 2):
    g[20][x] = '3'
levels.append(rows_to_text('08 · 数字 2026', g))

# 9 金字塔（钢砖加固）
g = blank()
for y in range(2, 18):
    half = (y - 1) // 2
    for x in range(35 - half, 35 + half + 1):
        g[y][x] = '3' if y > 10 else ('1' if (x + y) % 2 else '2')
levels.append(rows_to_text('09 · 金字塔', g))

# 10 双螺旋
g = blank()
for y in range(2, 20):
    x1 = 10 + int(10 * (1 + __import__('math').sin(y * 0.6)))
    x2 = 60 - int(10 * (1 + __import__('math').sin(y * 0.6)))
    if 0 <= x1 < COLS:
        g[y][x1] = '2'
        g[y][x1+1] = '1'
    if 0 <= x2 < COLS:
        g[y][x2] = '4'
        g[y][x2-1] = '3'
levels.append(rows_to_text('10 · 双螺旋', g))

# 11 棋盘
g = blank()
for y in range(1, 20):
    for x in range(4, 66):
        if (x + y) % 2 == 0:
            g[y][x] = '3' if y % 4 == 0 else '1'
        else:
            g[y][x] = '4' if (x + y) % 8 == 0 else '2'
levels.append(rows_to_text('11 · 棋盘', g))

# 12 终章：钢铁防线（密集钢砖 + 奖励砖）
g = blank()
frame(g, 2, 1, 67, 20, '3')
for y in range(2, 20):
    for x in range(3, 67):
        if y in (6, 12, 18) and x % 7 == 0:
            g[y][x] = '4'
        elif (x + y) % 3 == 0:
            g[y][x] = '1'
levels.append(rows_to_text('12 · 钢铁防线', g))

header = """# ============================================================
#  像素打砖块 · 流畅音效版 配置文件（12 关）
#  每个字符 = 一个像素砖块；改完重开生效；首页编辑器可改并保存
# ============================================================

SCREEN 900 640
GRID 70 24 12 10 84          # 列 行 砖宽 砖高 顶部Y
LIVES 3

PADDLE 90 10 620
BALL 4 340

DROP 16

# BRICK 字符 名称 血量 分数 颜色(RRGGBB) 掉落加成(%)
BRICK 1 黄砖 1 10 FFD600 0
BRICK 2 绿砖 1 15 21E621 0
BRICK 3 钢砖 2 30 6B6B8C 0
BRICK 4 奖励砖 1 20 FF8C00 25

# POWER 关键字 名称 权重 持续秒 颜色 字母
POWER EXPAND 加宽挡板 22 12 00C853 E
POWER MULTI  多重球   14  0 00B8D4 M
POWER LASER  单发激光 12 14 F50057 L
POWER LASER3 三向激光 10 14 FF4081 3
POWER LASER5 五向激光  8 14 E040FB 5
POWER LIFE   额外生命  6  0 FF5252 +
POWER SEAL   底部封闭 14 12 18FFFF B
POWER SCORE  得分     14  0 FFD600 $

"""

out = os.path.join(HERE, 'levels.txt')
with io.open(out, 'w', encoding='utf-8', newline='\n') as f:
    f.write(header)
    f.write('\n'.join(levels))
    f.write('\n')

print('generated', out, 'with', len(levels), 'levels')
