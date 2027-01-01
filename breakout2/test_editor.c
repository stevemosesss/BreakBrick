/* 编辑器与配置保存自测 */
#include "breakout.h"
#include <stdio.h>
#include <string.h>


/* audio.c 空实现，供逻辑自测链接（避免真实播放声音） */
int  audio_init(void) { return 0; }
void audio_shutdown(void) {}
void audio_play(int id) { (void)id; }
void audio_play_brick(int c) { (void)c; }
void audio_set_enabled(int on) { (void)on; }
int  audio_is_enabled(void) { return 1; }

void render_init(Game*g,HWND h){(void)g;(void)h;}
void render_rebuild_bricks(Game*g){(void)g;}
void render_update_brick(Game*g,int r,int c){(void)g;(void)r;(void)c;}
void render_draw(Game*g){(void)g;}
void render_shutdown(void){}
void render_menu_layout(Game*g,int*o,int*c){(void)g;(void)o;if(c)*c=0;}
LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){(void)h;(void)m;(void)w;(void)l;return 0;}

static Game g;
static Game g2;

int main(void)
{
    int before, after;
    FILE *f;
    char buf[4096];
    size_t n;

    config_load(&g, "levels.txt");
    game_enter_editor(&g);
    before = g.levels[0].brick_count;

    /* 在 (0,0) 放一块砖，再擦掉，验证砖块计数与保存 */
    game_editor_paint(&g, 0, 0, 0);
    after = g.levels[0].brick_count;
    printf("放置后砖块数 %d -> %d\n", before, after);
    if (after != before + 1 && g.levels[0].bricks[0][0].def < 0) {
        /* 原本那里已有砖块，擦除后再放 */
        game_editor_paint(&g, 0, 0, 1);
        game_editor_paint(&g, 0, 0, 0);
        printf("覆盖测试后砖块数 %d\n", g.levels[0].brick_count);
    }

    game_editor_save(&g);
    printf("save msg: %s\n", g.ed_msg);

    /* 重新加载验证文件结构完整 */
    {
        config_load(&g2, "levels.txt");
        printf("重载: 关卡数=%d 首关砖块=%d 网格=%dx%d\n",
               g2.level_count, g2.levels[0].brick_count, g2.cols, g2.rows);
        if (g2.level_count != g.level_count) return 1;
    }

    /* 确认配置头部参数没被破坏 */
    f = fopen("levels.txt", "rb");
    if (!f) return 1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    if (!strstr(buf, "GRID 70 24 12 10 84")) {
        printf("[FAIL] 保存破坏了 GRID 配置\n");
        return 1;
    }
    if (!strstr(buf, "POWER LASER")) {
        printf("[FAIL] 保存破坏了道具配置\n");
        return 1;
    }
    printf("[PASS] 编辑器保存与配置重载正常\n");
    return 0;
}
