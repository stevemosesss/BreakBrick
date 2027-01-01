/* 逻辑自测：验证鼠标瞄准挡板在两种模式下的行为 */
#include "breakout.h"
#include <stdio.h>
#include <stdlib.h>


/* audio.c 空实现，供逻辑自测链接（避免真实播放声音） */
int  audio_init(void) { return 0; }
void audio_shutdown(void) {}
void audio_play(int id) { (void)id; }
void audio_play_brick(int c) { (void)c; }
void audio_set_enabled(int on) { (void)on; }
int  audio_is_enabled(void) { return 1; }

void render_init(Game *g, HWND h) { (void)g; (void)h; }
void render_rebuild_bricks(Game *g) { (void)g; }
void render_update_brick(Game *g, int r, int c) { (void)g; (void)r; (void)c; }
void render_draw(Game *g) { (void)g; }
void render_shutdown(void) {}
void render_menu_layout(Game *g, int *o, int *c) { (void)g; (void)o; if (c) *c = 0; }
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{ (void)h; (void)m; (void)w; (void)l; return 0; }

static void settle(Game *g)
{
    int i;
    for (i = 0; i < 200; i++) game_update(g, STEP_MS / 1000.0f);
}

int main(void)
{
    static Game g;
    float y0;

    config_load(&g, "levels.txt");
    game_start(&g);

    /* --- 水平模式 --- */
    game_set_paddle_mode(&g, PADDLE_HORIZONTAL);
    y0 = g.paddle_y;
    game_aim_paddle(&g, 100.0f, 400.0f);   /* 鼠标移到左侧、较高位置 */
    settle(&g);
    printf("[水平] 鼠标(100,400) -> 挡板X=%.1f Y=%.1f\n", g.paddle_x, g.paddle_y);
    if (g.paddle_x > 100.0f) { printf("[FAIL] 水平模式 X 未跟随鼠标\n"); return 1; }
    if (g.paddle_y != y0)    { printf("[FAIL] 水平模式 Y 不应变化\n"); return 1; }

    /* --- 自由模式 --- */
    game_set_paddle_mode(&g, PADDLE_FREE);
    game_aim_paddle(&g, 800.0f, 450.0f);   /* 鼠标移到右侧、中部 */
    settle(&g);
    printf("[自由] 鼠标(800,450) -> 挡板X=%.1f Y=%.1f\n", g.paddle_x, g.paddle_y);
    if (g.paddle_x < 600.0f) { printf("[FAIL] 自由模式 X 未跟随鼠标\n"); return 1; }
    if (g.paddle_y < 400.0f || g.paddle_y > 480.0f) {
        printf("[FAIL] 自由模式 Y 未跟随鼠标\n"); return 1;
    }

    /* --- 自由模式 Y 边界：鼠标移到砖块区，挡板不得越界进入砖块 --- */
    game_aim_paddle(&g, 450.0f, 10.0f);
    settle(&g);
    printf("[自由] 鼠标Y=10 -> 挡板Y=%.1f (下界)\n", g.paddle_y);
    {
        float brick_bottom = g.brick_top + g.rows * g.brick_h;
        if (g.paddle_y < brick_bottom) {
            printf("[FAIL] 挡板进入砖块区\n"); return 1;
        }
    }

    /* --- 球从挡板下方撞击：应向下反弹（自由模式特有） --- */
    {
        Ball *b = &g.balls[0];
        memset(b, 0, sizeof(*b));
        b->active = 1; b->stuck = 0; b->radius = g.ball_radius;
        b->x = g.paddle_x + g.paddle_w_cur * 0.5f;
        b->y = g.paddle_y + g.paddle_h + b->radius * 0.5f;  /* 挡板下方 */
        b->vx = 0.0f; b->vy = -g.ball_speed;                 /* 向上飞，撞挡板底面 */
        g.state = ST_PLAY;
        game_update(&g, STEP_MS / 1000.0f);
        printf("[碰撞] 球撞挡板底面后 vy=%.1f\n", b->vy);
        if (b->vy <= 0) { printf("[FAIL] 底面撞击应向下反弹\n"); return 1; }
    }

    printf("[PASS] 鼠标控制挡板两种模式均正确\n");
    return 0;
}
