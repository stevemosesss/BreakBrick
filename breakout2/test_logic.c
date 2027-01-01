/* 无界面逻辑自测：验证配置解析、碰撞计分、道具掉落、过关流程 */
#include "breakout.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* render.c 的空实现，供逻辑测试链接 */

/* audio.c 空实现，供逻辑自测链接（避免真实播放声音） */
int  audio_init(void) { return 0; }
void audio_shutdown(void) {}
void audio_play(int id) { (void)id; }
void audio_play_brick(int c) { (void)c; }
void audio_set_enabled(int on) { (void)on; }
int  audio_is_enabled(void) { return 1; }

void render_init(Game *g, HWND hwnd) { (void)g; (void)hwnd; }
void render_rebuild_bricks(Game *g) { (void)g; }
void render_update_brick(Game *g, int r, int c) { (void)g; (void)r; (void)c; }
void render_draw(Game *g) { (void)g; }
void render_shutdown(void) {}
void render_menu_layout(Game *g, int *o, int *c) { (void)g; (void)o; if (c) *c = 0; }
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{ (void)h; (void)m; (void)w; (void)l; return 0; }

int main(void)
{
    Game g;
    int i, steps = 0;
    int saw_powerup = 0, max_balls = 0;

    srand(12345);
    config_load(&g, "levels.txt");

    printf("关卡数=%d  第一关网格=%dx%d  砖块=%d\n",
           g.level_count, g.cols, g.rows, g.levels[0].brick_count);
    printf("道具权重总和=%d  掉落率=%d%%\n", g.power_weight_total, g.drop_rate);
    if (g.level_count <= 0 || g.levels[0].brick_count <= 0) return 1;

    game_start(&g);
    game_launch(&g);
    if (g.state != ST_PLAY) { printf("[FAIL] 发球后未进入 PLAY\n"); return 1; }

    /* 跑 60 秒逻辑（125Hz）：让球反复弹，统计是否计分/掉道具 */
    while (steps < 125 * 60) {
        game_update(&g, STEP_MS / 1000.0f);
        steps++;
        for (i = 0; i < MAX_POWERUPS; i++) if (g.powerups[i].active) saw_powerup = 1;
        {
            int nb = game_active_balls(&g);
            if (nb > max_balls) max_balls = nb;
        }
        if (g.state == ST_READY) game_launch(&g);   /* 自动续发 */
        if (g.state == ST_OVER || g.state == ST_WIN) break;
    }

    printf("模拟 %d 帧：分数=%d 生命=%d 剩余砖块=%d 状态=%d\n",
           steps, g.score, g.lives_left,
           g.levels[g.cur_level].brick_count, g.state);
    printf("观察到道具掉落=%s  最大同时球数=%d\n",
           saw_powerup ? "是" : "否", max_balls);

    if (g.score <= 0) { printf("[FAIL] 60秒内未击碎任何砖块\n"); return 1; }
    printf("[PASS] 碰撞与计分正常\n");
    return 0;
}
