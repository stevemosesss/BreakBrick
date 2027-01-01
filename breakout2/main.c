/* ============================================================
 * main.c —— Win32 入口、消息循环、固定步长主循环
 *
 * 性能要点：
 *  1. 逻辑固定 125Hz（STEP_MS=8），渲染跟随显示器刷新，二者解耦
 *  2. 输入用 GetAsyncKeyState 轮询，比键盘消息更跟手
 *  3. 后台切换（WM_ACTIVATE）自动暂停并重置计时，避免 dt 爆炸
 * ============================================================ */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "breakout.h"
#include <stdio.h>
#include <time.h>

static Game         g_game;
static HWND         g_hwnd = NULL;
static int          g_running = 1;
static int          g_key_pause = 0;
static int          g_key_restart = 0;
static int          g_key_launch = 0;
static int          g_key_confirm = 0;
static int          g_key_back = 0;
static int          g_key_up = 0, g_key_down = 0;
static int          g_key_left = 0, g_key_right = 0;
static int          g_key_mode = 0;            /* M 键：切换挡板模式（边沿触发） */
static int          g_paint_drag = 0;          /* 编辑器鼠标拖拽绘制中 */

/* ---------------- 键盘：首页 ---------------- */
static void input_menu(void)
{
    int up, down, enter;
    up    = (GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState('W') & 0x8000);
    down  = (GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState('S') & 0x8000);
    enter = (GetAsyncKeyState(VK_RETURN) & 0x8000);

    if (up && !g_key_up) {
        g_game.menu_sel--;
        if (g_game.menu_sel < 0) g_game.menu_sel = MENU_COUNT - 1;
    }
    if (down && !g_key_down) {
        g_game.menu_sel++;
        if (g_game.menu_sel >= MENU_COUNT) g_game.menu_sel = 0;
    }
    g_key_up = up;  g_key_down = down;

    if (enter && !g_key_confirm) {
        switch (g_game.menu_sel) {
        case MENU_START:
            game_start(&g_game);
            break;
        case MENU_EDITOR:
            game_enter_editor(&g_game);
            break;
        case MENU_QUIT:
            PostQuitMessage(0);
            g_running = 0;
            break;
        default:
            break;
        }
    }
    g_key_confirm = enter;
}

/* ---------------- 键盘：编辑器 ---------------- */
static void input_editor(void)
{
    int up, down, left, right;
    int enter, esc, space, erase;
    int i;

    up    = (GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState('W') & 0x8000);
    down  = (GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState('S') & 0x8000);
    left  = (GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState('A') & 0x8000);
    right = (GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState('D') & 0x8000);
    enter = (GetAsyncKeyState(VK_RETURN) & 0x8000);
    esc   = (GetAsyncKeyState(VK_ESCAPE) & 0x8000);
    space = (GetAsyncKeyState(VK_SPACE) & 0x8000);
    erase = (GetAsyncKeyState('0') & 0x8000) ||
            (GetAsyncKeyState(VK_DELETE) & 0x8000) ||
            (GetAsyncKeyState(VK_BACK) & 0x8000);

    if (up && !g_key_up)    game_editor_move(&g_game, -1, 0);
    if (down && !g_key_down) game_editor_move(&g_game, 1, 0);
    if (left && !g_key_left) game_editor_move(&g_game, 0, -1);
    if (right && !g_key_right) game_editor_move(&g_game, 0, 1);
    g_key_up = up; g_key_down = down; g_key_left = left; g_key_right = right;

    for (i = 0; i < g_game.brick_def_count && i < 9; i++) {
        char key = (char)('1' + i);
        if (GetAsyncKeyState(key) & 0x8000) game_editor_set_brush(&g_game, i + 1);
    }
    if (erase) game_editor_set_brush(&g_game, EDITOR_ERASER);

    if (space && !g_key_launch) {
        game_editor_paint(&g_game, g_game.ed_row, g_game.ed_col,
                          g_game.ed_brush == EDITOR_ERASER);
    }
    g_key_launch = space;

    if (enter && !g_key_confirm) game_editor_save(&g_game);
    g_key_confirm = enter;

    if (esc && !g_key_back) {
        game_enter_menu(&g_game);
    }
    g_key_back = esc;
}

/* ---------------- 键盘：游戏中 ---------------- */
static void input_game(void)
{
    int dx = 0, dy = 0;
    int space, pause, restart, esc, mode;

    if (GetAsyncKeyState(VK_LEFT)  & 0x8000) dx -= 1;
    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) dx += 1;
    if (GetAsyncKeyState('A') & 0x8000) dx -= 1;
    if (GetAsyncKeyState('D') & 0x8000) dx += 1;
    if (g_game.paddle_mode == PADDLE_FREE) {
        if ((GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState('W') & 0x8000)) dy -= 1;
        if ((GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState('S') & 0x8000)) dy += 1;
    }
    /* 键盘按下才接管；没按键时不覆盖鼠标设定的目标 */
    if (dx || dy) game_move_paddle_xy(&g_game, 1.0f / 125.0f, dx, dy);

    space   = (GetAsyncKeyState(VK_SPACE) & 0x8000) ? 1 : 0;
    pause   = (GetAsyncKeyState('P') & 0x8000) ? 1 : 0;
    restart = (GetAsyncKeyState('R') & 0x8000) ? 1 : 0;
    esc     = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) ? 1 : 0;
    mode    = (GetAsyncKeyState('M') & 0x8000) ? 1 : 0;

    if (mode && !g_key_mode) {
        game_set_paddle_mode(&g_game,
            g_game.paddle_mode == PADDLE_FREE ? PADDLE_HORIZONTAL : PADDLE_FREE);
    }
    g_key_mode = mode;

    /* N 键切换音效开关（边沿触发） */
    {
        static int key_sound = 0;
        int s = (GetAsyncKeyState('N') & 0x8000) ? 1 : 0;
        if (s && !key_sound) audio_set_enabled(!audio_is_enabled());
        key_sound = s;
    }

    if (space && !g_key_launch) {
        if (g_game.state == ST_READY) {
            game_launch(&g_game);
        } else if (g_game.state == ST_PLAY && g_game.t_laser > 0) {
            game_fire_laser(&g_game);
        }
    }
    g_key_launch = space;

    if (pause && !g_key_pause) {
        if (g_game.state == ST_PLAY) g_game.state = ST_PAUSE;
        else if (g_game.state == ST_PAUSE) g_game.state = ST_PLAY;
    }
    g_key_pause = pause;

    if (restart && !g_key_restart) game_start(&g_game);
    g_key_restart = restart;

    if (esc && !g_key_back) game_enter_menu(&g_game);
    g_key_back = esc;
}

static void handle_input(void)
{
    switch (g_game.state) {
    case ST_MENU:
        input_menu();
        break;
    case ST_EDITOR:
        input_editor();
        break;
    default:
        input_game();
        break;
    }
}

/* ---------------- 窗口过程 ---------------- */
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_DESTROY:
        g_running = 0;
        PostQuitMessage(0);
        return 0;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) {
            if (g_game.state == ST_PLAY) g_game.state = ST_PAUSE;
        }
        return 0;

    case WM_SIZE:
        render_resize(hwnd);    /* 窗口缩放：重算等比布局 */
        return 0;

    case WM_KEYDOWN:
        return 0;               /* 输入统一走 GetAsyncKeyState */

    case WM_LBUTTONDOWN: {
        float lx, ly; int x, y;
        render_client_to_logic(LOWORD(lp), HIWORD(lp), &lx, &ly);
        x = (int)lx; y = (int)ly;
        int items[MENU_COUNT], n = 0, i;
        if (g_game.state == ST_MENU) {
            render_menu_layout(&g_game, items, &n);
            for (i = 0; i < n; i++) {
                if (y >= items[i*2] && y <= items[i*2+1]) {
                    g_game.menu_sel = i;
                    if (i == MENU_START) game_start(&g_game);
                    else if (i == MENU_EDITOR) game_enter_editor(&g_game);
                    else if (i == MENU_QUIT) { PostQuitMessage(0); g_running = 0; }
                    break;
                }
            }
        } else if (g_game.state == ST_EDITOR) {
            Level *lv = &g_game.levels[g_game.ed_level];
            int col = (x - g_game.grid_x) / g_game.brick_w;
            int row = (y - g_game.brick_top) / g_game.brick_h;
            if (row >= 0 && row < lv->rows && col >= 0 && col < lv->cols) {
                g_paint_drag = 1;
                game_editor_paint(&g_game, row, col,
                                  g_game.ed_brush == EDITOR_ERASER);
            }
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        float lx, ly; int x, y;
        render_client_to_logic(LOWORD(lp), HIWORD(lp), &lx, &ly);
        x = (int)lx; y = (int)ly;
        if (g_paint_drag && g_game.state == ST_EDITOR) {
            Level *lv = &g_game.levels[g_game.ed_level];
            int col = (x - g_game.grid_x) / g_game.brick_w;
            int row = (y - g_game.brick_top) / g_game.brick_h;
            if (row >= 0 && row < lv->rows && col >= 0 && col < lv->cols) {
                game_editor_paint(&g_game, row, col,
                                  g_game.ed_brush == EDITOR_ERASER);
            }
        } else if (g_game.state == ST_PLAY || g_game.state == ST_READY ||
                   g_game.state == ST_PAUSE) {
            /* 游戏中鼠标实时瞄准挡板：水平模式只取 X，自由模式 X/Y 都取 */
            game_aim_paddle(&g_game, (float)x, (float)y);
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        g_paint_drag = 0;
        return 0;

    case WM_RBUTTONDOWN: {
        float lx, ly; int x, y;
        render_client_to_logic(LOWORD(lp), HIWORD(lp), &lx, &ly);
        x = (int)lx; y = (int)ly;
        if (g_game.state == ST_EDITOR) {
            Level *lv = &g_game.levels[g_game.ed_level];
            int col = (x - g_game.grid_x) / g_game.brick_w;
            int row = (y - g_game.brick_top) / g_game.brick_h;
            if (row >= 0 && row < lv->rows && col >= 0 && col < lv->cols) {
                g_paint_drag = 1;
                game_editor_paint(&g_game, row, col, 1);   /* 右键恒为擦除 */
            }
        }
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;               /* 自己绘制背景，避免闪烁 */

    default:
        return DefWindowProc(hwnd, msg, wp, lp);
    }
}

/* ---------------- 入口 ---------------- */
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show)
{
    WNDCLASSW wc;
    MSG msg;
    LARGE_INTEGER freq, last, now;
    double acc = 0.0, frame_ms, render_acc = 0.0;
    const double render_interval = 1000.0 / 60.0;   /* 渲染上限 60fps，避免过高重绘闪屏 */
    int client_w, client_h;
    RECT rc;
    char cfg_path[MAX_PATH] = "levels.txt";

    (void)hPrev; (void)cmd;

    srand((unsigned int)time(NULL));
    timeBeginPeriod(1);         /* 提升 Sleep/定时器精度到 1ms，减少卡顿 */
    audio_init();               /* 程序化音效：无音频设备时静默降级 */

    /* 加载配置（找不到 levels.txt 时用内置默认关卡） */
    config_load(&g_game, cfg_path);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"BreakoutGDI";
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    if (!RegisterClassW(&wc)) return 1;

    client_w = g_game.screen_w;
    client_h = g_game.screen_h;
    SetRect(&rc, 0, 0, client_w, client_h);
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);

    g_hwnd = CreateWindowExW(0, L"BreakoutGDI",
                        L"像素打砖块 · 道具版  [窗口可缩放 / 首页关卡编辑]",
                        WS_OVERLAPPEDWINDOW,
                        CW_USEDEFAULT, CW_USEDEFAULT,
                        rc.right - rc.left, rc.bottom - rc.top,
                        NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    render_init(&g_game, g_hwnd);
    game_enter_menu(&g_game);           /* 启动进入首页 */

    /* 高精度计时：GetTickCount 只有 ~15ms 精度，会让逻辑步数忽多忽少造成卡顿。
       QueryPerformanceCounter 提供微秒级精度，固定步长真正稳定。 */
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    acc = 0.0;

    while (g_running) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { g_running = 0; break; }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!g_running) break;

        handle_input();

        QueryPerformanceCounter(&now);
        frame_ms = (double)(now.QuadPart - last.QuadPart) * 1000.0 / freq.QuadPart;
        last = now;
        acc += frame_ms;
        if (acc > 250.0) acc = 250.0;          /* 卡顿后限幅，避免追帧爆炸 */

        while (acc >= STEP_MS) {
            game_update(&g_game, STEP_MS / 1000.0f);
            acc -= STEP_MS;
        }

        /* 渲染限帧：60fps 上限。逻辑仍按 125Hz 步进，手感不受影响；
           减少无谓的全屏重绘是消除闪烁与降低 CPU 占用的关键。 */
        render_acc += frame_ms;
        if (render_acc >= render_interval) {
            render_draw(&g_game);
            while (render_acc >= render_interval) render_acc -= render_interval;
        }
        Sleep(1);
    }

    timeEndPeriod(1);
    audio_shutdown();
    render_shutdown();
    DestroyWindow(g_hwnd);
    return 0;
}
