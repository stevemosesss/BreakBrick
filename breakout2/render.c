/* ============================================================
 * render.c —— GDI 双缓冲渲染（像素砖块 + 首页 + 编辑器）
 *
 * 性能要点：
 *  1. 后台缓冲 DC + 兼容位图：一次 BitBlt 上屏，无闪烁
 *  2. 砖块层预渲染到独立位图，击碎只更新那一格（脏矩形）
 *  3. GDI 对象缓存，字体 UTF-8 -> UTF-16 用 TextOutW
 * ============================================================ */
#include "breakout.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static HDC     g_hdcScreen = NULL;
static HDC     g_hdcMem    = NULL;
static HBITMAP g_bmpMem    = NULL;
static HDC     g_hdcBrick  = NULL;
static HBITMAP g_bmpBrick  = NULL;

static HBRUSH  g_brBg      = NULL;
static HBRUSH  g_brField   = NULL;
static HBRUSH  g_brPaddle  = NULL;
static HBRUSH  g_brPaddleHot = NULL;
static HBRUSH  g_brBall    = NULL;
static HBRUSH  g_brShield  = NULL;
static HBRUSH  g_brWhite   = NULL;
static HBRUSH  g_brGray    = NULL;
static HPEN    g_penNone   = NULL;
static HPEN    g_penCursor = NULL;
static HFONT   g_fontUI    = NULL;
static HFONT   g_fontBig   = NULL;
static HFONT   g_fontTitle = NULL;
static int     g_w = 0, g_h = 0;

/* 窗口缩放：逻辑分辨率固定 g_w×g_h，等比缩放居中到客户区，四周留边。
   这样无论窗口怎么拉，布局比例恒定、不会乱。 */
static float   g_scale = 1.0f;     /* 客户区像素 / 逻辑像素 */
static int     g_offx = 0, g_offy = 0;  /* 逻辑画面在客户区中的偏移 */
static HWND    g_hwnd = NULL;      /* 缓存窗口句柄，供缩放上屏用 */

/* 首页菜单项矩形缓存（y0,y1 交替），供鼠标命中 */
static int     g_menu_rects[MENU_COUNT * 2];

static DWORD to_gdi_color(DWORD rgb)
{
    return ((rgb & 0xFF) << 16) | (rgb & 0x00FF00) | ((rgb >> 16) & 0xFF);
}

/* 动态颜色画刷缓存：粒子/道具每帧要画几十个不同颜色的方块，
   若每次 CreateSolidBrush/DeleteObject 会造成明显卡顿。
   颜色种类有限（<64），用线性查找的小缓存即可，命中率接近 100%。 */
#define BRUSH_CACHE_SIZE 64
static struct { DWORD rgb; HBRUSH h; } g_brush_cache[BRUSH_CACHE_SIZE];
static int g_brush_cache_n = 0;

static HBRUSH cached_brush(DWORD gdi_rgb)
{
    int i;
    for (i = 0; i < g_brush_cache_n; i++) {
        if (g_brush_cache[i].rgb == gdi_rgb) return g_brush_cache[i].h;
    }
    if (g_brush_cache_n < BRUSH_CACHE_SIZE) {
        HBRUSH h = CreateSolidBrush(gdi_rgb);
        g_brush_cache[g_brush_cache_n].rgb = gdi_rgb;
        g_brush_cache[g_brush_cache_n].h = h;
        g_brush_cache_n++;
        return h;
    }
    return (HBRUSH)GetStockObject(WHITE_BRUSH);   /* 缓存满时降级 */
}

static void utf8_to_wide(const char *src, wchar_t *dst, int n)
{
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, n);
}

static void draw_text(HDC dc, int x, int y, const char *text, HFONT font,
                      COLORREF color, int center)
{
    wchar_t wbuf[192];
    SIZE sz;
    utf8_to_wide(text, wbuf, 192);
    SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    GetTextExtentPoint32W(dc, wbuf, (int)wcslen(wbuf), &sz);
    if (center) x -= sz.cx / 2;
    TextOutW(dc, x, y, wbuf, (int)wcslen(wbuf));
}

/* ---------------- 初始化 / 销毁 ---------------- */
void render_init(Game *g, HWND hwnd)
{
    g_hwnd = hwnd;
    g_hdcScreen = GetDC(hwnd);
    g_w = g->screen_w;  g_h = g->screen_h;

    g_hdcMem = CreateCompatibleDC(g_hdcScreen);
    g_bmpMem = CreateCompatibleBitmap(g_hdcScreen, g_w, g_h);
    SelectObject(g_hdcMem, g_bmpMem);

    {
        int bw = g->cols * g->brick_w;
        int bh = g->rows * g->brick_h;
        g_hdcBrick = CreateCompatibleDC(g_hdcScreen);
        g_bmpBrick = CreateCompatibleBitmap(g_hdcScreen, bw, bh);
        SelectObject(g_hdcBrick, g_bmpBrick);
    }

    g_brBg        = CreateSolidBrush(to_gdi_color(0x1B2A4A));   /* 深蓝底，贴近参考图 */
    g_brField     = CreateSolidBrush(to_gdi_color(0x142037));   /* 游戏区更深 */
    g_brPaddle    = CreateSolidBrush(to_gdi_color(0xFFFFFF));
    g_brPaddleHot = CreateSolidBrush(to_gdi_color(0xFFD600));
    g_brBall      = CreateSolidBrush(to_gdi_color(0xFFFFFF));
    g_brShield    = CreateSolidBrush(to_gdi_color(0x18FFFF));
    g_brWhite     = (HBRUSH)GetStockObject(WHITE_BRUSH);
    g_brGray      = CreateSolidBrush(to_gdi_color(0x6B6B8C));
    g_penNone     = CreatePen(PS_NULL, 0, 0);
    g_penCursor   = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));

    g_fontUI = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH, L"Microsoft YaHei");
    g_fontBig = CreateFontW(-30, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                            DEFAULT_PITCH, L"Microsoft YaHei");
    g_fontTitle = CreateFontW(-46, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                              DEFAULT_PITCH, L"Microsoft YaHei");

    render_resize(hwnd);
}

/* 窗口尺寸变化：按较小比例缩放，保持逻辑画面完整且居中 */
void render_resize(HWND hwnd)
{
    RECT rc;
    int cw, ch;
    if (!hwnd || !g_w || !g_h) return;
    GetClientRect(hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return;
    g_scale = (float)cw / g_w;
    if ((float)ch / g_h < g_scale) g_scale = (float)ch / g_h;
    g_offx = (int)((cw - g_w * g_scale) * 0.5f);
    g_offy = (int)((ch - g_h * g_scale) * 0.5f);

    /* 关键：GetDC 返回的 HDC 裁剪区域固定在获取时的客户区尺寸。
       窗口缩放后必须重新获取，否则旧区域残留造成重影。 */
    if (g_hdcScreen) ReleaseDC(hwnd, g_hdcScreen);
    g_hdcScreen = GetDC(hwnd);
}

/* 客户区坐标 -> 逻辑坐标（鼠标命中/挡板控制用） */
void render_client_to_logic(int cx, int cy, float *lx, float *ly)
{
    if (g_scale <= 0.0f) g_scale = 1.0f;
    if (lx) *lx = (cx - g_offx) / g_scale;
    if (ly) *ly = (cy - g_offy) / g_scale;
}

void render_shutdown(void)
{
    {
        int i;
        for (i = 0; i < g_brush_cache_n; i++) {
            if (g_brush_cache[i].h) DeleteObject(g_brush_cache[i].h);
        }
        g_brush_cache_n = 0;
    }
    if (g_brBg) DeleteObject(g_brBg);
    if (g_brField) DeleteObject(g_brField);
    if (g_brPaddle) DeleteObject(g_brPaddle);
    if (g_brPaddleHot) DeleteObject(g_brPaddleHot);
    if (g_brBall) DeleteObject(g_brBall);
    if (g_brShield) DeleteObject(g_brShield);
    if (g_brGray) DeleteObject(g_brGray);
    if (g_penNone) DeleteObject(g_penNone);
    if (g_penCursor) DeleteObject(g_penCursor);
    if (g_fontUI) DeleteObject(g_fontUI);
    if (g_fontBig) DeleteObject(g_fontBig);
    if (g_fontTitle) DeleteObject(g_fontTitle);
    if (g_bmpBrick) DeleteObject(g_bmpBrick);
    if (g_hdcBrick) DeleteDC(g_hdcBrick);
    if (g_bmpMem) DeleteObject(g_bmpMem);
    if (g_hdcMem) DeleteDC(g_hdcMem);
    g_hdcScreen = NULL;
}

/* ---------------- 像素砖块层 ---------------- */
static void paint_one_brick(HDC dc, Game *g, const Brick *bk, int x, int y)
{
    int bw = g->brick_w, bh = g->brick_h;
    /* 满格填充：相邻砖块连成整片，像素图案更饱满；不留缝、不画高光 */
    SelectObject(dc, g_penNone);
    if (!bk->alive) {
        SelectObject(dc, g_brField);
    } else {
        HBRUSH hb = CreateSolidBrush(to_gdi_color(bk->color));
        SelectObject(dc, hb);
        Rectangle(dc, x, y, x + bw, y + bh);
        DeleteObject(hb);
        return;
    }
    Rectangle(dc, x, y, x + bw, y + bh);
}

void render_rebuild_bricks(Game *g)
{
    int r, c;
    int bw = g->cols * g->brick_w;
    int bh = g->rows * g->brick_h;
    if (!g_hdcBrick) return;

    SelectObject(g_hdcBrick, g_brField);
    SelectObject(g_hdcBrick, g_penNone);
    Rectangle(g_hdcBrick, 0, 0, bw, bh);

    for (r = 0; r < g->rows; r++) {
        for (c = 0; c < g->cols; c++) {
            const Brick *bk = &g->levels[g->cur_level].bricks[r][c];
            if (bk->def < 0) continue;
            paint_one_brick(g_hdcBrick, g, bk,
                            c * g->brick_w, r * g->brick_h);
        }
    }
}

void render_update_brick(Game *g, int row, int col)
{
    const Brick *bk;
    if (!g_hdcBrick) return;
    if (row < 0 || row >= g->rows || col < 0 || col >= g->cols) return;
    bk = &g->levels[g->cur_level].bricks[row][col];
    paint_one_brick(g_hdcBrick, g, bk, col * g->brick_w, row * g->brick_h);
}

/* 把逻辑缓冲等比缩放上屏：先清空整块客户区，再居中贴逻辑画面 */
static void present(void)
{
    RECT rc;
    int cw, ch;
    HDC dc;
    int dw, dh;
    if (!g_hwnd) return;
    /* 每帧重新取客户区 DC：GetDC 的裁剪区域随窗口尺寸变化，
       缓存 HDC 会在缩放后留下旧区域残影。 */
    dc = GetDC(g_hwnd);
    if (!dc) return;
    GetClientRect(g_hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;

    dw = (int)(g_w * g_scale);
    dh = (int)(g_h * g_scale);
    /* 先铺满背景（黑边区），再贴图。用同一个 DC 连续操作，避免中间态闪烁。 */
    {
        RECT full = {0, 0, cw, ch};
        FillRect(dc, &full, g_brBg);
    }
    if (fabsf(g_scale - 1.0f) < 0.001f && g_offx == 0 && g_offy == 0) {
        /* 1:1 直接拷贝，无滤波抖动、最快 */
        BitBlt(dc, 0, 0, g_w, g_h, g_hdcMem, 0, 0, SRCCOPY);
    } else {
        /* 缩放：COLORONCOLOR 避免半色调带来的边缘闪动 */
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchBlt(dc, g_offx, g_offy, dw, dh,
                   g_hdcMem, 0, 0, g_w, g_h, SRCCOPY);
    }
    ReleaseDC(g_hwnd, dc);
}

/* ---------------- 首页 ---------------- */
void render_menu_layout(Game *g, int *items_out, int *count_out)
{
    int base_y = g->screen_h / 2 - 20;
    int i;
    (void)g;
    for (i = 0; i < MENU_COUNT; i++) {
        int y = base_y + i * 58;
        items_out[i * 2]     = y;
        items_out[i * 2 + 1] = y + 40;
    }
    if (count_out) *count_out = MENU_COUNT;
}

static void draw_menu(Game *g)
{
    HDC dc = g_hdcMem;
    static const char *labels[] = { "开始游戏", "关卡自定义", "退出" };
    int i;
    int base_y = g->screen_h / 2 - 20;

    draw_text(dc, g_w / 2, 120, "像素打砖块", g_fontTitle,
              RGB(255, 214, 0), TRUE);
    draw_text(dc, g_w / 2, 180, "PIXEL  BREAKOUT", g_fontUI,
              RGB(140, 170, 220), TRUE);

    render_menu_layout(g, g_menu_rects, NULL);
    for (i = 0; i < MENU_COUNT; i++) {
        int y = base_y + i * 58;
        int sel = (i == g->menu_sel);
        SelectObject(dc, sel ? g_brPaddle : g_brField);
        SelectObject(dc, g_penNone);
        Rectangle(dc, g_w / 2 - 170, y - 6, g_w / 2 + 170, y + 40);
        draw_text(dc, g_w / 2, y, labels[i], g_fontBig,
                  sel ? RGB(30, 42, 74) : RGB(225, 232, 245), TRUE);
    }

    draw_text(dc, g_w / 2, g_h - 110,
              "↑↓ 选择   Enter 确认   也可鼠标点击", g_fontUI,
              RGB(150, 170, 200), TRUE);
    draw_text(dc, g_w / 2, g_h - 80,
              "道具：加宽 / 多球 / 单发·三向·五向激光 / 底封 / 加命 / 加分",
              g_fontUI, RGB(120, 145, 185), TRUE);
    draw_text(dc, g_w / 2, g_h - 52,
              "鼠标控制挡板 · 游戏中 M 切换水平/自由 · N 开关音效",
              g_fontUI, RGB(120, 145, 185), TRUE);
}

/* ---------------- 编辑器 ---------------- */
static void draw_editor(Game *g)
{
    HDC dc = g_hdcMem;
    Level *lv = &g->levels[g->ed_level];
    int r, c;
    char buf[192];
    int palette_y = g_h - 74;

    draw_text(dc, 20, 14, "关卡自定义", g_fontBig, RGB(255, 214, 0), FALSE);
    snprintf(buf, sizeof(buf), "关卡 %d/%d  %s   砖块数 %d",
             g->ed_level + 1, g->level_count, lv->name, lv->brick_count);
    draw_text(dc, 300, 24, buf, g_fontUI, RGB(190, 210, 240), FALSE);

    /* 网格背景 */
    SelectObject(dc, g_brField);
    SelectObject(dc, g_penNone);
    Rectangle(dc, g->grid_x - 2, g->brick_top - 2,
              g->grid_x + lv->cols * g->brick_w + 2,
              g->brick_top + lv->rows * g->brick_h + 2);

    /* 直接画格子（编辑器不走预渲染层） */
    for (r = 0; r < lv->rows; r++) {
        for (c = 0; c < lv->cols; c++) {
            Brick *bk = &lv->bricks[r][c];
            if (bk->def < 0 || !bk->alive) continue;
            {
                HBRUSH hb = CreateSolidBrush(to_gdi_color(bk->color));
                SelectObject(dc, hb);
                Rectangle(dc, g->grid_x + c * g->brick_w,
                          g->brick_top + r * g->brick_h,
                          g->grid_x + (c + 1) * g->brick_w,
                          g->brick_top + (r + 1) * g->brick_h);
                DeleteObject(hb);
            }
        }
    }

    /* 光标 */
    SelectObject(dc, g_penCursor);
    SelectObject(dc, (HBRUSH)GetStockObject(NULL_BRUSH));
    Rectangle(dc, g->grid_x + g->ed_col * g->brick_w - 1,
              g->brick_top + g->ed_row * g->brick_h - 1,
              g->grid_x + (g->ed_col + 1) * g->brick_w,
              g->brick_top + (g->ed_row + 1) * g->brick_h);

    /* 调色板 */
    draw_text(dc, 20, palette_y - 26, "笔刷：", g_fontUI,
              RGB(200, 215, 240), FALSE);
    {
        int x = 90;
        /* 橡皮擦 */
        SelectObject(dc, g_brField);
        SelectObject(dc, g_penNone);
        Rectangle(dc, x, palette_y - 20, x + 26, palette_y + 6);
        draw_text(dc, x + 8, palette_y - 18, "0", g_fontUI,
                  RGB(220, 225, 235), FALSE);
        if (g->ed_brush == EDITOR_ERASER) {
            SelectObject(dc, g_penCursor);
            SelectObject(dc, (HBRUSH)GetStockObject(NULL_BRUSH));
            Rectangle(dc, x - 2, palette_y - 22, x + 28, palette_y + 8);
        }
        x += 40;
        for (r = 0; r < g->brick_def_count && r < 9; r++) {
            HBRUSH hb = CreateSolidBrush(to_gdi_color(g->brick_defs[r].color));
            SelectObject(dc, hb);
            Rectangle(dc, x, palette_y - 20, x + 26, palette_y + 6);
            DeleteObject(hb);
            snprintf(buf, sizeof(buf), "%d", r + 1);
            draw_text(dc, x + 8, palette_y - 18, buf, g_fontUI,
                      RGB(20, 24, 32), FALSE);
            if (g->ed_brush == r + 1) {
                SelectObject(dc, g_penCursor);
                SelectObject(dc, (HBRUSH)GetStockObject(NULL_BRUSH));
                Rectangle(dc, x - 2, palette_y - 22, x + 28, palette_y + 8);
            }
            x += 40;
        }
    }

    draw_text(dc, 20, g_h - 30, g->ed_msg, g_fontUI,
              g->ed_dirty ? RGB(255, 200, 90) : RGB(150, 200, 160), FALSE);
    draw_text(dc, g_w - 20, g_h - 30,
              "[ ] 切换关卡   Enter 保存   Esc 返回首页", g_fontUI,
              RGB(150, 170, 200), TRUE);
}

/* ---------------- HUD ---------------- */
static void draw_hud(Game *g)
{
    HDC dc = g_hdcMem;
    char buf[128];
    int y = 16;

    snprintf(buf, sizeof(buf), "分数  %d", g->score);
    draw_text(dc, 16, y, buf, g_fontUI, RGB(230, 235, 245), FALSE);
    snprintf(buf, sizeof(buf), "生命  %d", g->lives_left);
    draw_text(dc, 170, y, buf, g_fontUI, RGB(255, 120, 120), FALSE);
    snprintf(buf, sizeof(buf), "关卡  %d/%d  %s",
             g->cur_level + 1, g->level_count, g->levels[g->cur_level].name);
    draw_text(dc, 310, y, buf, g_fontUI, RGB(160, 200, 255), FALSE);
    snprintf(buf, sizeof(buf), "掉落率  %d%%", g->drop_rate);
    draw_text(dc, g_w - 92, y, buf, g_fontUI, RGB(180, 190, 205), FALSE);

    /* 第三行：当局统计（道具数 / 挡住数 / 击碎数 / 激光数 / 时长） */
    {
        int mm = (int)g->stat_time / 60, ss = (int)g->stat_time % 60;
        snprintf(buf, sizeof(buf),
                 "当局  道具 x%d   挡住 x%d   击碎 x%d   激光 x%d   时长 %02d:%02d",
                 g->stat_powerups, g->stat_blocks, g->stat_bricks,
                 g->stat_lasers, mm, ss);
        draw_text(dc, 16, 64, buf, g_fontUI, RGB(140, 230, 200), FALSE);
    }

    {
        int bx = 16, by = 42;
        if (g->t_expand > 0) {
            snprintf(buf, sizeof(buf), "加宽 %.0fs", g->t_expand);
            draw_text(dc, bx, by, buf, g_fontUI, RGB(0, 220, 100), FALSE);
            bx += 92;
        }
        if (g->t_laser > 0) {
            snprintf(buf, sizeof(buf), "激光 x%d  %.0fs [空格]",
                     g->laser_shots, g->t_laser);
            draw_text(dc, bx, by, buf, g_fontUI, RGB(255, 90, 160), FALSE);
            bx += 170;
        }
        if (g->t_seal > 0) {
            snprintf(buf, sizeof(buf), "底封 %.0fs", g->t_seal);
            draw_text(dc, bx, by, buf, g_fontUI, RGB(40, 240, 240), FALSE);
        }

        /* 控制模式提示（第二行右端），自由模式额外显示 Y 坐标 */
        if (g->paddle_mode == PADDLE_FREE) {
            snprintf(buf, sizeof(buf), "鼠标 XY 自由  Y=%d  [M 切换]",
                     (int)g->paddle_y);
            draw_text(dc, g_w - 250, by, buf, g_fontUI, RGB(255, 200, 90), FALSE);
        } else {
            draw_text(dc, g_w - 250, by, "鼠标水平  [M 切自由]", g_fontUI,
                      RGB(150, 200, 255), FALSE);
        }
    }
}

/* ---------------- 状态覆盖层 ---------------- */
static void draw_overlay(Game *g)
{
    HDC dc = g_hdcMem;
    char buf[128];

    SelectObject(dc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SelectObject(dc, g_penNone);
    Rectangle(dc, g_w / 2 - 300, g_h / 2 - 88,
              g_w / 2 + 300, g_h / 2 + 88);

    switch (g->state) {
    case ST_READY:
        draw_text(dc, g_w / 2, g_h / 2 - 20,
                  g->paddle_mode == PADDLE_FREE
                      ? "按 空格 发球    鼠标移动挡板（可上下）"
                      : "按 空格 发球    鼠标左右移动挡板", g_fontBig,
                  RGB(240, 245, 255), TRUE);
        break;
    case ST_PAUSE:
        draw_text(dc, g_w / 2, g_h / 2 - 20, "已暂停  [P 继续]",
                  g_fontBig, RGB(240, 245, 255), TRUE);
        break;
    case ST_CLEAR:
        draw_text(dc, g_w / 2, g_h / 2 - 20, "过关！", g_fontBig,
                  RGB(120, 255, 180), TRUE);
        break;
    case ST_OVER:
    case ST_WIN: {
        int mm, ss;
        if (g->state == ST_WIN) {
            draw_text(dc, g_w / 2, g_h / 2 - 58, "全部通关！", g_fontBig,
                      RGB(255, 220, 90), TRUE);
        } else {
            draw_text(dc, g_w / 2, g_h / 2 - 58, "游戏结束", g_fontBig,
                      RGB(255, 110, 110), TRUE);
        }
        snprintf(buf, sizeof(buf), "最终得分  %d", g->score);
        draw_text(dc, g_w / 2, g_h / 2 - 14, buf, g_fontUI,
                  RGB(230, 235, 245), TRUE);
        mm = (int)g->stat_time / 60; ss = (int)g->stat_time % 60;
        snprintf(buf, sizeof(buf), "道具 x%d   挡住 x%d   击碎 x%d   激光 x%d   时长 %02d:%02d",
                 g->stat_powerups, g->stat_blocks, g->stat_bricks,
                 g->stat_lasers, mm, ss);
        draw_text(dc, g_w / 2, g_h / 2 + 14, buf, g_fontUI,
                  RGB(140, 230, 200), TRUE);
        draw_text(dc, g_w / 2, g_h / 2 + 44, "[R 重开  Esc 首页]", g_fontUI,
                  RGB(160, 180, 210), TRUE);
        break;
    }
    default:
        break;
    }
}

/* ---------------- 主绘制 ---------------- */
void render_draw(Game *g)
{
    HDC dc = g_hdcMem;
    int i;
    if (!g_hdcMem) return;

    SelectObject(dc, g_brBg);
    SelectObject(dc, g_penNone);
    Rectangle(dc, 0, 0, g_w, g_h);

    if (g->state == ST_MENU) {
        draw_menu(g);
        present();
        return;
    }
    if (g->state == ST_EDITOR) {
        draw_editor(g);
        present();
        return;
    }

    /* 游戏区背景 */
    SelectObject(dc, g_brField);
    Rectangle(dc, g->grid_x - 6, g->brick_top - 6,
              g_w - (g->grid_x - 6), g_h - 6);

    /* 砖块层：一次 BitBlt */
    if (g_hdcBrick) {
        BitBlt(dc, g->grid_x, g->brick_top,
               g->cols * g->brick_w, g->rows * g->brick_h,
               g_hdcBrick, 0, 0, SRCCOPY);
    }

    if (g->t_seal > 0) {
        /* 底部封闭：整条亮线，带闪烁提示剩余时间 */
        int blink = (g->t_seal < 3.0f) && ((int)(g->t_seal * 6) % 2 == 0);
        if (!blink) {
            SelectObject(dc, g_brShield);
            Rectangle(dc, g->grid_x - 6, g_h - 12, g_w - (g->grid_x - 6), g_h - 6);
        }
    }

    /* 道具 */
    for (i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *pu = &g->powerups[i];
        char letter[2];
        if (!pu->active) continue;
        SelectObject(dc, cached_brush(to_gdi_color(g->power_defs[pu->type].color)));
        Rectangle(dc, (int)pu->x - 9, (int)pu->y - 9,
                  (int)pu->x + 9, (int)pu->y + 9);
        letter[0] = g->power_defs[pu->type].letter;
        letter[1] = 0;
        draw_text(dc, (int)pu->x, (int)pu->y - 8, letter, g_fontUI,
                  RGB(10, 12, 16), FALSE);
    }

    /* 激光 */
    if (g->t_laser > 0) {
        SelectObject(dc, g_brBall);
        for (i = 0; i < MAX_LASERS; i++) {
            Laser *l = &g->lasers[i];
            if (!l->active) continue;
            Rectangle(dc, (int)l->x - 1, (int)l->y - 12,
                      (int)l->x + 1, (int)l->y);
        }
    }

    /* 挡板 */
    SelectObject(dc, g->t_expand > 0 ? g_brPaddleHot : g_brPaddle);
    Rectangle(dc, (int)g->paddle_x, (int)g->paddle_y,
              (int)(g->paddle_x + g->paddle_w_cur),
              (int)(g->paddle_y + g->paddle_h));

    /* 激光道具：挡板中央画一个小枪口图标 */
    if (g->t_laser > 0) {
        int cx = (int)(g->paddle_x + g->paddle_w_cur * 0.5f);
        int py = (int)g->paddle_y;
        SelectObject(dc, g_brBall);
        /* 枪管（伸出挡板上沿） */
        Rectangle(dc, cx - 4, py - 8, cx + 4, py + 2);
        /* 枪口两侧耳片 */
        Rectangle(dc, cx - 7, py - 5, cx - 4, py);
        Rectangle(dc, cx + 4, py - 5, cx + 7, py);
        /* 枪口亮芯 */
        SelectObject(dc, g_brShield);
        Rectangle(dc, cx - 2, py - 10, cx + 2, py - 7);
    }

    /* 球 */
    SelectObject(dc, g_brBall);
    for (i = 0; i < MAX_BALLS; i++) {
        Ball *b = &g->balls[i];
        int r = (int)b->radius;
        if (!b->active) continue;
        Ellipse(dc, (int)b->x - r, (int)b->y - r,
                (int)b->x + r, (int)b->y + r);
    }

    /* 粒子 */
    for (i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &g->particles[i];
        if (!p->active) continue;
        SelectObject(dc, cached_brush(to_gdi_color(p->color)));
        Rectangle(dc, (int)p->x, (int)p->y,
                  (int)p->x + p->size, (int)p->y + p->size);
    }

    draw_hud(g);
    if (g->state != ST_PLAY) draw_overlay(g);

    present();
}
