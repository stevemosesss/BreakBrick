/* 自测：新道具系统（多弹量激光 / 删除减速 / 底部封闭） */
#include "breakout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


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
void render_resize(HWND h) { (void)h; }
void render_client_to_logic(int x, int y, float *lx, float *ly)
{ if (lx) *lx = (float)x; if (ly) *ly = (float)y; }
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{ (void)h; (void)m; (void)w; (void)l; return 0; }

/* 直接调用内部逻辑：通过拾取道具触发 apply_power */
static void pickup(Game *g, int type)
{
    int i;
    for (i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *pu = &g->powerups[i];
        if (pu->active) continue;
        memset(pu, 0, sizeof(*pu));
        pu->active = 1; pu->type = type;
        pu->x = g->paddle_x + g->paddle_w_cur * 0.5f;
        pu->y = g->paddle_y;    /* 落在挡板上立刻被拾取 */
        break;
    }
    game_update(g, STEP_MS / 1000.0f);
}

int main(void)
{
    static Game g;
    int i, n;

    srand(42);
    config_load(&g, "levels.txt");
    game_start(&g);

    /* 配置解析：无 SLOW/SHIELD，有 LASER3/LASER5/SEAL */
    printf("道具数=%d  权重和=%d\n", PWR_COUNT, g.power_weight_total);
    if (strcmp(g.power_defs[PWR_LASER3].name, "三向激光") != 0) {
        printf("[FAIL] LASER3 配置未解析\n"); return 1;
    }
    if (strcmp(g.power_defs[PWR_SEAL].name, "底部封闭") != 0) {
        printf("[FAIL] SEAL 配置未解析\n"); return 1;
    }
    if (g.power_weight_total != 100) {
        printf("[FAIL] 权重和不是 100\n"); return 1;
    }

    /* 激光升级：单发 -> 三向 -> 五向 */
    g.state = ST_PLAY;
    pickup(&g, PWR_LASER);
    printf("吃单发后 laser_shots=%d\n", g.laser_shots);
    if (g.laser_shots != 1) { printf("[FAIL] 单发\n"); return 1; }
    pickup(&g, PWR_LASER3);
    printf("吃三向后 laser_shots=%d\n", g.laser_shots);
    if (g.laser_shots != 3) { printf("[FAIL] 三向\n"); return 1; }
    pickup(&g, PWR_LASER5);
    printf("吃五向后 laser_shots=%d\n", g.laser_shots);
    if (g.laser_shots != 5) { printf("[FAIL] 五向\n"); return 1; }

    /* 齐射：发射后应有 5 发活跃激光，且有不同 vx（扇形） */
    memset(g.lasers, 0, sizeof(g.lasers));
    game_fire_laser(&g);
    n = 0;
    for (i = 0; i < MAX_LASERS; i++) if (g.lasers[i].active) n++;
    printf("齐射激光数=%d\n", n);
    if (n != 5) { printf("[FAIL] 五向齐射数量\n"); return 1; }
    if (g.lasers[0].vx == g.lasers[1].vx) {
        printf("[FAIL] 扇形角度未区分\n"); return 1;
    }

    /* 底部封闭：球下落撞底应反弹，不掉命 */
    {
        Ball *b = &g.balls[0];
        int lives = g.lives_left;
        memset(b, 0, sizeof(*b));
        b->active = 1; b->stuck = 0; b->radius = g.ball_radius;
        b->x = 200.0f; b->y = (float)g.screen_h - g.ball_radius + 1.0f;
        b->vx = 0.0f; b->vy = g.ball_speed;   /* 向下 */
        pickup(&g, PWR_SEAL);
        if (g.t_seal <= 0) { printf("[FAIL] 底封未激活\n"); return 1; }
        game_update(&g, STEP_MS / 1000.0f);
        printf("底封球 vy=%.1f y=%.1f 生命=%d\n", b->vy, b->y, g.lives_left);
        if (b->vy >= 0) { printf("[FAIL] 底封未反弹\n"); return 1; }
        if (g.lives_left != lives) { printf("[FAIL] 底封仍掉命\n"); return 1; }
    }

    printf("[PASS] 新道具系统全部正确\n");
    return 0;
}
