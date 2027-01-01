#ifndef BREAKOUT_H
#define BREAKOUT_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ============================================================
 * 编译期上限：全部用静态数组，避免运行期 malloc/free（对象池）
 * ============================================================ */
/* 注意：Game 结构体较大（关卡网格占主要空间）。
   12 关 × 40×80 砖 ≈ 0.96MB；使用处必须声明为 static（放全局区，不入栈）。 */
#define MAX_LEVELS      12
#define MAX_ROWS        40
#define MAX_COLS        80
#define MAX_BRICKS      (MAX_ROWS * MAX_COLS)
#define MAX_BALLS       32
#define MAX_POWERUPS    64
#define MAX_PARTICLES   256
#define MAX_LASERS      32
#define MAX_BRICK_DEFS  16
#define MAX_POWER_DEFS  12
#define MAX_NAME        64

/* 逻辑固定步长 125Hz，渲染与逻辑解耦 */
#define STEP_MS         8

/* 挡板控制模式
 *   0 = PADDLE_HORIZONTAL：鼠标只控制水平坐标，挡板固定在底部
 *   1 = PADDLE_FREE      ：鼠标同时控制水平 + 竖直坐标
 * 编译时可用 -DPADDLE_MODE_DEFAULT=1 改变默认值；运行时按 M 切换。 */
#define PADDLE_HORIZONTAL 0
#define PADDLE_FREE       1
#ifndef PADDLE_MODE_DEFAULT
#define PADDLE_MODE_DEFAULT PADDLE_HORIZONTAL
#endif
/* 挡板跟随鼠标目标的最大速度（px/s）：够快以跟手，又避免瞬移穿过球 */
#define PADDLE_FOLLOW_SPEED 2600.0f

/* ============================================================
 * 数据结构
 * ============================================================ */
typedef struct {
    char    ch;
    char    name[MAX_NAME];
    int     hp;
    int     score;
    DWORD   color;          /* 0x00RRGGBB */
    int     drop_bonus;     /* 击碎该类砖块时追加的掉落概率（百分点） */
} BrickDef;

typedef enum {
    PWR_EXPAND = 0,         /* 加宽挡板 */
    PWR_MULTI,              /* 多球 */
    PWR_LASER,              /* 单发激光 */
    PWR_LASER3,             /* 三向激光（3 发） */
    PWR_LASER5,             /* 五向激光（5 发） */
    PWR_LIFE,               /* 加命 */
    PWR_SEAL,               /* 底部封闭（球撞底反弹，不掉命） */
    PWR_SCORE,              /* 加分 */
    PWR_COUNT
} PowerType;

typedef struct {
    char    name[MAX_NAME];
    int     weight;         /* 相对权重，0 表示不掉落 */
    float   duration;       /* 秒；0 = 瞬时生效 */
    DWORD   color;
    char    letter;         /* 掉落物上显示的字母 */
} PowerDef;

typedef struct {
    int     hp;
    int     score;
    int     def;            /* BrickDef 下标，-1 表示空 */
    DWORD   color;
    int     drop_bonus;
    int     alive;
} Brick;

typedef struct {
    char    name[MAX_NAME];
    int     rows, cols;
    Brick   bricks[MAX_ROWS][MAX_COLS];
    int     brick_count;    /* 存活砖块数 */
} Level;

typedef struct {
    float   x, y;
    float   vx, vy;
    float   radius;
    int     active;
    int     stuck;          /* 粘在挡板上，等待发球 */
} Ball;

typedef struct {
    float   x, y, vy;
    int     type;
    int     active;
} PowerUp;

typedef struct {
    float   x, y, vx, vy;
    float   life;
    DWORD   color;
    int     size;
    int     active;
} Particle;

typedef struct {
    float   x, y;
    float   vx, vy;         /* 支持多向齐射 */
    int     active;
} Laser;

typedef enum {
    ST_MENU = 0,            /* 首页菜单 */
    ST_EDITOR,              /* 关卡编辑器 */
    ST_READY,               /* 等待发球 */
    ST_PLAY,
    ST_PAUSE,
    ST_CLEAR,               /* 过关过渡 */
    ST_OVER,
    ST_WIN
} GameState;

/* 首页菜单项 */
typedef enum {
    MENU_START = 0,
    MENU_EDITOR,
    MENU_QUIT,
    MENU_COUNT
} MenuItem;

/* 编辑器当前选中的砖块（0 = 橡皮擦，1..n = brick_defs 下标+1） */
#define EDITOR_ERASER  0

typedef struct {
    /* ---- 配置 ---- */
    int     screen_w, screen_h;
    int     cols, rows;
    int     brick_w, brick_h, brick_top;
    int     grid_x;                         /* 砖块区域左边距，加载关卡时居中计算 */
    float   paddle_w, paddle_h, paddle_speed;
    float   ball_radius, ball_speed;
    int     lives;
    int     drop_rate;                  /* 基础掉落概率（百分点 0..100） */

    BrickDef brick_defs[MAX_BRICK_DEFS];
    int      brick_def_count;
    PowerDef power_defs[PWR_COUNT];
    int      power_weight_total;

    Level   levels[MAX_LEVELS];
    int     level_count;
    int     cur_level;

    /* ---- 运行时 ---- */
    GameState state;
    int     score;
    int     lives_left;
    float   paddle_x, paddle_y;         /* 当前实际位置 */
    float   paddle_target_x, paddle_target_y;  /* 鼠标/键盘设定的目标位置 */
    float   paddle_w_cur;
    int     paddle_mode;        /* PADDLE_HORIZONTAL / PADDLE_FREE */
    int     combo;

    Ball      balls[MAX_BALLS];
    int       ball_count;
    PowerUp   powerups[MAX_POWERUPS];
    Particle  particles[MAX_PARTICLES];
    Laser     lasers[MAX_LASERS];

    float   t_expand, t_laser;                     /* 剩余秒数 */
    int     laser_shots;                            /* 每次发射的子弹数：1/3/5 */
    float   t_seal;                                 /* 底部封闭剩余秒数 */
    int     clear_timer;                            /* 过关倒计时（逻辑帧） */
    int     shake;                                  /* 屏幕震动强度 */

    /* ---- 当局统计 ---- */
    int     stat_powerups;      /* 本局拾取道具总数 */
    int     stat_blocks;        /* 本局挡板成功挡球次数 */
    int     stat_bricks;        /* 本局击碎砖块数 */
    int     stat_lasers;        /* 本局发射激光次数 */
    float   stat_time;          /* 本局游戏时长（秒） */

    /* ---- 首页 / 编辑器 ---- */
    int     menu_sel;          /* 当前选中的菜单项 */
    int     ed_level;          /* 编辑器正在编辑的关卡下标 */
    int     ed_row, ed_col;    /* 编辑器光标 */
    int     ed_brush;          /* 当前笔刷：0=擦除，1..=brick_defs 下标+1 */
    int     ed_dirty;          /* 是否有未保存修改 */
    char    ed_msg[128];       /* 编辑器底部提示 */
} Game;

/* ============================================================
 * 模块接口
 * ============================================================ */

/* config.c */
int  config_load(Game *g, const char *path);
void config_defaults(Game *g);
int  config_save(const Game *g, const char *path);

/* audio.c —— 程序化音效 */
int  audio_init(void);
void audio_shutdown(void);
void audio_play(int id);
void audio_play_brick(int combo);
void audio_set_enabled(int on);
int  audio_is_enabled(void);
/* 音效 ID（与 audio.h 一致，此处重复定义避免 game.c 依赖 audio.h） */
enum {
    SFX_BRICK = 0, SFX_BRICK2, SFX_BRICK3, SFX_PADDLE, SFX_LASER,
    SFX_POWERUP, SFX_WALL, SFX_LOSE, SFX_CLEAR, SFX_COUNT
};

/* game.c */
void game_enter_menu(Game *g);
void game_enter_editor(Game *g);
void game_editor_move(Game *g, int dr, int dc);
void game_editor_set_brush(Game *g, int b);
void game_editor_paint(Game *g, int row, int col, int erase);
void game_editor_switch_level(Game *g, int delta);
void game_editor_save(Game *g);
void game_load_level(Game *g, int index);
void game_start(Game *g);
void game_update(Game *g, float dt);
void game_launch(Game *g);
void game_fire_laser(Game *g);
void game_move_paddle(Game *g, float dt, int dir);   /* 键盘：水平 */
void game_move_paddle_xy(Game *g, float dt, int dx, int dy); /* 键盘：水平+竖直 */
void game_set_paddle_mode(Game *g, int mode);        /* 切换控制模式 */
void game_aim_paddle(Game *g, float mouse_x, float mouse_y); /* 鼠标瞄准挡板 */
int  game_active_balls(const Game *g);

/* render.c */
void render_menu_layout(Game *g, int *items_out, int *count_out);  /* 返回菜单项矩形，供鼠标命中 */
void render_init(Game *g, HWND hwnd);
void render_resize(HWND hwnd);                          /* 窗口尺寸变化时重算缩放 */
void render_client_to_logic(int cx, int cy, float *lx, float *ly); /* 鼠标坐标反变换 */
void render_rebuild_bricks(Game *g);
void render_update_brick(Game *g, int row, int col);
void render_draw(Game *g);
void render_shutdown(void);

/* main.c */
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

#endif /* BREAKOUT_H */
