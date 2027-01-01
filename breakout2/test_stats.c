/* 自测：当局统计与音效触发（用桩记录音效调用） */
#include "breakout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 音效调用记录桩 */
static int sfx_count[SFX_COUNT];
int  audio_init(void) { return 1; }
void audio_shutdown(void) {}
void audio_play(int id) { if (id >= 0 && id < SFX_COUNT) sfx_count[id]++; }
void audio_play_brick(int c) { sfx_count[c >= 8 ? SFX_BRICK3 : c >= 4 ? SFX_BRICK2 : SFX_BRICK]++; }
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

int main(void)
{
    static Game g;
    int i;

    srand(7);
    memset(sfx_count, 0, sizeof(sfx_count));
    config_load(&g, "levels.txt");
    game_start(&g);

    printf("关卡数=%d\n", g.level_count);
    if (g.level_count != 12) { printf("[FAIL] 关卡数不是12\n"); return 1; }

    /* 初始统计应为 0 */
    if (g.stat_powerups || g.stat_blocks || g.stat_bricks || g.stat_lasers) {
        printf("[FAIL] 新局统计未清零\n"); return 1;
    }

    /* 模拟：发射激光 */
    g.state = ST_PLAY;
    g.t_laser = 10.0f; g.laser_shots = 3;
    game_fire_laser(&g);
    printf("激光统计=%d  激光音效=%d\n", g.stat_lasers, sfx_count[SFX_LASER]);
    if (g.stat_lasers != 1 || sfx_count[SFX_LASER] != 1) {
        printf("[FAIL] 激光统计/音效\n"); return 1;
    }

    /* 模拟：拾取道具 */
    {
        PowerUp *pu = &g.powerups[0];
        memset(pu, 0, sizeof(*pu));
        pu->active = 1; pu->type = PWR_LIFE;
        pu->x = g.paddle_x + g.paddle_w_cur * 0.5f;
        pu->y = g.paddle_y;
        game_update(&g, STEP_MS / 1000.0f);
    }
    printf("道具统计=%d  道具音效=%d\n", g.stat_powerups, sfx_count[SFX_POWERUP]);
    if (g.stat_powerups != 1 || sfx_count[SFX_POWERUP] != 1) {
        printf("[FAIL] 道具统计/音效\n"); return 1;
    }

    /* 模拟：球撞挡板（挡住数 + 挡板音效） */
    {
        Ball *b = &g.balls[0];
        memset(b, 0, sizeof(*b));
        b->active = 1; b->stuck = 0; b->radius = g.ball_radius;
        b->x = g.paddle_x + g.paddle_w_cur * 0.5f;
        b->y = g.paddle_y - b->radius * 0.5f;   /* 顶面重叠 */
        b->vx = 0; b->vy = g.ball_speed;
        game_update(&g, STEP_MS / 1000.0f);
        printf("挡住统计=%d  挡板音效=%d\n", g.stat_blocks, sfx_count[SFX_PADDLE]);
        if (g.stat_blocks < 1 || sfx_count[SFX_PADDLE] < 1) {
            printf("[FAIL] 挡住统计/音效\n"); return 1;
        }
    }

    /* 模拟：击碎砖块（击碎数 + 砖块音效） */
    {
        int before = g.stat_bricks;
        /* 直接打第一块存活砖 */
        for (i = 0; i < MAX_BALLS; i++) {
            Ball *b = &g.balls[i];
            if (b->active) { b->active = 0; }
        }
        /* 用激光反复打第一块存活砖（硬砖需多发）直到击碎 */
        {
            int r = -1, c = -1, shot, found = 0;
            for (r = 0; r < g.rows && !found; r++) {
                for (c = 0; c < g.cols; c++) {
                    if (g.levels[g.cur_level].bricks[r][c].alive) {
                        found = 1;
                        break;
                    }
                }
            }
            if (!found) { printf("[FAIL] 找不到存活砖\n"); return 1; }
            r--;   /* 外层 for 在 break 后仍执行了一次 r++ */
            for (shot = 0; shot < 8 && g.stat_bricks <= before; shot++) {
                Laser *l;
                memset(g.lasers, 0, sizeof(g.lasers));
                g.laser_shots = 1; g.t_laser = 5;
                l = &g.lasers[0];
                l->active = 1;
                l->x = (float)(g.grid_x + c * g.brick_w + g.brick_w * 0.5f);
                l->y = (float)(g.brick_top + r * g.brick_h + g.brick_h - 2);
                l->vx = 0; l->vy = -760.0f;
                for (i = 0; i < 6; i++) game_update(&g, STEP_MS / 1000.0f);
            }
        }
        printf("击碎统计=%d (前=%d)  砖块音效=%d\n",
               g.stat_bricks, before, sfx_count[SFX_BRICK] + sfx_count[SFX_BRICK2] + sfx_count[SFX_BRICK3]);
        if (g.stat_bricks <= before) {
            printf("[FAIL] 击碎统计未增加\n"); return 1;
        }
    }

    /* 时长统计 */
    if (g.stat_time <= 0) { printf("[FAIL] 时长统计未累计\n"); return 1; }
    printf("时长统计=%.2fs\n", g.stat_time);

    printf("[PASS] 统计与音效触发全部正确\n");
    return 0;
}
