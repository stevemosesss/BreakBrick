/* ============================================================
 * game.c —— 游戏逻辑：碰撞、道具、关卡、对象池
 *
 * 性能要点：
 *  1. 固定时间步长（STEP_MS），逻辑与帧率解耦
 *  2. 全部实体用静态数组 + active 标志的对象池，无 malloc
 *  3. 碰撞用平方距离，避免 sqrt
 *  4. 球速用标量归一化，避免每段都开方
 * ============================================================ */
#include "breakout.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* ---------------- 内部工具 ---------------- */
static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* 用平方距离做圆-矩形碰撞，最近点法 */
static int circle_rect(float cx, float cy, float r,
                       float rx, float ry, float rw, float rh)
{
    float nx = clampf(cx, rx, rx + rw);
    float ny = clampf(cy, ry, ry + rh);
    float dx = cx - nx, dy = cy - ny;
    return (dx * dx + dy * dy) <= (r * r);
}

/* 归一化速度到指定速率（只在反弹后调用，多数情况免开方） */
static void normalize_speed(Ball *b, float speed)
{
    float sq = b->vx * b->vx + b->vy * b->vy;
    if (sq < 1e-6f) { b->vx = speed; b->vy = 0; return; }
    float inv = speed / sqrtf(sq);
    b->vx *= inv;  b->vy *= inv;
}

/* ============================================================
 * 首页菜单 / 关卡编辑器
 * ============================================================ */
void game_enter_menu(Game *g)
{
    g->state = ST_MENU;
    g->menu_sel = MENU_START;
}

void game_enter_editor(Game *g)
{
    g->state = ST_EDITOR;
    g->ed_level = g->cur_level;
    if (g->ed_level >= g->level_count) g->ed_level = g->level_count - 1;
    if (g->ed_level < 0) g->ed_level = 0;
    g->ed_row = 0;
    g->ed_col = 0;
    g->ed_brush = 1;
    g->ed_dirty = 0;
    snprintf(g->ed_msg, sizeof(g->ed_msg),
             "方向键移动  1-4选砖  0擦除  空格放置  Enter保存  Esc返回");
}

void game_editor_move(Game *g, int dr, int dc)
{
    const Level *lv = &g->levels[g->ed_level];
    int maxr = lv->rows > 0 ? lv->rows - 1 : 0;
    int maxc = lv->cols > 0 ? lv->cols - 1 : 0;
    g->ed_row += dr;  g->ed_col += dc;
    if (g->ed_row < 0) g->ed_row = 0;
    if (g->ed_row > maxr) g->ed_row = maxr;
    if (g->ed_col < 0) g->ed_col = 0;
    if (g->ed_col > maxc) g->ed_col = maxc;
}

void game_editor_set_brush(Game *g, int b)
{
    if (b < 0) b = 0;
    if (b > g->brick_def_count) b = g->brick_def_count;
    g->ed_brush = b;
}

void game_editor_paint(Game *g, int row, int col, int erase)
{
    Level *lv;
    Brick *bk;
    if (g->level_count <= 0) return;
    lv = &g->levels[g->ed_level];
    if (row < 0 || row >= lv->rows || col < 0 || col >= lv->cols) return;
    bk = &lv->bricks[row][col];

    if (erase || g->ed_brush == EDITOR_ERASER) {
        if (bk->def >= 0 && bk->alive) lv->brick_count--;
        memset(bk, 0, sizeof(*bk));
        bk->def = -1;
    } else {
        int di = g->ed_brush - 1;
        if (di < 0 || di >= g->brick_def_count) return;
        if (bk->def < 0 || !bk->alive) lv->brick_count++;
        bk->def = di;
        bk->hp = g->brick_defs[di].hp;
        bk->score = g->brick_defs[di].score;
        bk->color = g->brick_defs[di].color;
        bk->drop_bonus = g->brick_defs[di].drop_bonus;
        bk->alive = 1;
    }
    g->ed_dirty = 1;
    g->ed_row = row;
    g->ed_col = col;
}

void game_editor_switch_level(Game *g, int delta)
{
    if (g->level_count <= 0) return;
    g->ed_level += delta;
    if (g->ed_level < 0) g->ed_level = 0;
    if (g->ed_level >= g->level_count) g->ed_level = g->level_count - 1;
    g->ed_row = 0;
    g->ed_col = 0;
}

void game_editor_save(Game *g)
{
    if (config_save(g, "levels.txt")) {
        g->ed_dirty = 0;
        snprintf(g->ed_msg, sizeof(g->ed_msg), "已保存到 levels.txt");
    } else {
        snprintf(g->ed_msg, sizeof(g->ed_msg), "保存失败：检查 levels.txt 是否可写");
    }
}

/* ---------------- 关卡 ---------------- */
void game_load_level(Game *g, int index)
{
    int r, c;
    Level *lv;
    if (g->level_count <= 0) return;
    if (index < 0) index = 0;
    if (index >= g->level_count) index = g->level_count - 1;
    g->cur_level = index;
    lv = &g->levels[index];

    /* 从配置模板恢复本关所有砖块的血量（支持重玩） */
    lv->brick_count = 0;
    for (r = 0; r < MAX_ROWS; r++) {
        for (c = 0; c < MAX_COLS; c++) {
            Brick *bk = &lv->bricks[r][c];
            if (bk->def < 0) continue;
            bk->hp = g->brick_defs[bk->def].hp;
            bk->alive = 1;
            lv->brick_count++;
        }
    }

    /* 重置动态实体 */
    memset(g->balls, 0, sizeof(g->balls));
    memset(g->powerups, 0, sizeof(g->powerups));
    memset(g->particles, 0, sizeof(g->particles));
    memset(g->lasers, 0, sizeof(g->lasers));
    g->ball_count = 0;
    g->t_expand = g->t_laser = g->t_seal = 0.0f;
    g->laser_shots = 1;
    g->combo = 0;
    g->shake = 0;

    /* 网格水平居中；挡板/球复位 */
    {
        float grid_w = (float)(g->cols * g->brick_w);
        int margin = (int)((g->screen_w - grid_w) * 0.5f);
        if (margin < 0) margin = 0;
        g->grid_x = margin;
    }
    g->paddle_w_cur = g->paddle_w;
    g->paddle_x = (g->screen_w - g->paddle_w_cur) * 0.5f;
    g->paddle_y = (float)(g->screen_h - 56);
    g->paddle_target_x = g->paddle_x;
    g->paddle_target_y = g->paddle_y;

    /* 创建主球，粘在挡板上 */
    {
        Ball *b = &g->balls[0];
        b->active = 1;  b->stuck = 1;
        b->radius = g->ball_radius;
        b->x = g->paddle_x + g->paddle_w_cur * 0.5f;
        b->y = g->paddle_y - b->radius - 1.0f;
        b->vx = 0;  b->vy = 0;
        g->ball_count = 1;
    }
    g->state = ST_READY;

    render_rebuild_bricks(g);
}

void game_start(Game *g)
{
    g->score = 0;
    g->lives_left = g->lives;
    g->cur_level = 0;
    /* 统计从新的一局开始清零 */
    g->stat_powerups = g->stat_blocks = g->stat_bricks = 0;
    g->stat_lasers = 0;
    g->stat_time = 0.0f;
    game_load_level(g, 0);
}

void game_launch(Game *g)
{
    int i;
    if (g->state != ST_READY) return;
    for (i = 0; i < MAX_BALLS; i++) {
        Ball *b = &g->balls[i];
        if (b->active && b->stuck) {
            b->stuck = 0;
            b->vx = g->ball_speed * 0.42f;
            b->vy = -g->ball_speed * 0.91f;
            normalize_speed(b, g->ball_speed);
        }
    }
    g->state = ST_PLAY;
}

int game_active_balls(const Game *g)
{
    int i, n = 0;
    for (i = 0; i < MAX_BALLS; i++) if (g->balls[i].active) n++;
    return n;
}

/* ---------------- 粒子 ---------------- */
static void spawn_particles(Game *g, float x, float y, DWORD color, int n)
{
    int i, made = 0;
    for (i = 0; i < MAX_PARTICLES && made < n; i++) {
        Particle *p = &g->particles[i];
        if (p->active) continue;
        float a = (float)(rand() % 628) / 100.0f;
        float sp = 40.0f + (float)(rand() % 120);
        p->x = x; p->y = y;
        p->vx = cosf(a) * sp;
        p->vy = sinf(a) * sp;
        p->life = 0.35f + (float)(rand() % 30) / 100.0f;
        p->color = color;
        p->size = 2 + rand() % 3;
        p->active = 1;
        made++;
    }
}

/* ---------------- 道具 ---------------- */
static int pick_power_type(const Game *g)
{
    /* 加权随机：各道具按其 weight 占比被抽中 */
    int total = g->power_weight_total;
    int r, acc = 0, i;
    if (total <= 0) return -1;
    r = rand() % total;
    for (i = 0; i < PWR_COUNT; i++) {
        acc += g->power_defs[i].weight;
        if (r < acc) return i;
    }
    return PWR_COUNT - 1;
}

static void try_drop_power(Game *g, float x, float y, int bonus)
{
    int i, type;
    /* 概率 = drop_rate + bonus，上限 100 */
    int chance = g->drop_rate + bonus;
    if (chance <= 0) return;
    if ((rand() % 100) >= chance) return;
    type = pick_power_type(g);
    if (type < 0) return;

    for (i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *pu = &g->powerups[i];
        if (pu->active) continue;
        pu->x = x;  pu->y = y;
        pu->vy = 120.0f;
        pu->type = type;
        pu->active = 1;
        return;
    }
}

static void apply_power(Game *g, int type)
{
    switch (type) {
    case PWR_EXPAND:
        g->paddle_w_cur = g->paddle_w * 1.6f;
        g->t_expand = g->power_defs[type].duration;
        break;
    case PWR_MULTI: {
        /* 每个活跃球分裂成左右两路，上限受对象池约束 */
        int i, n = game_active_balls(g);
        for (i = 0; i < MAX_BALLS && n < MAX_BALLS - 1; i++) {
            Ball src = g->balls[i];
            int j;
            if (!src.active || src.stuck) continue;
            for (j = 0; j < MAX_BALLS; j++) {
                Ball *nb = &g->balls[j];
                if (nb->active) continue;
                *nb = src;
                nb->vy = -fabsf(src.vy);
                nb->vx = src.vx > 0 ? -src.vx - 40 : -src.vx + 40;
                normalize_speed(nb, g->ball_speed);
                n++;
                break;
            }
        }
        break;
    }
    case PWR_LASER:
    case PWR_LASER3:
    case PWR_LASER5:
        /* 激光弹数只升不降，时间刷新；1/3/5 发 */
        g->t_laser = g->power_defs[type].duration;
        {
            int shots = (type == PWR_LASER5) ? 5 : (type == PWR_LASER3) ? 3 : 1;
            if (shots > g->laser_shots) g->laser_shots = shots;
        }
        break;
    case PWR_LIFE:
        g->lives_left++;
        break;
    case PWR_SEAL:
        /* 底部封闭：持续时间内球撞底反弹，不掉命 */
        g->t_seal = g->power_defs[type].duration;
        break;
    case PWR_SCORE:
        g->score += 500;
        break;
    default:
        break;
    }
    g->stat_powerups++;                   /* 统计：拾取道具数 */
    audio_play(SFX_POWERUP);              /* 道具音效 */
    spawn_particles(g, g->paddle_x + g->paddle_w_cur * 0.5f,
                    g->paddle_y, g->power_defs[type].color, 18);
}

void game_fire_laser(Game *g)
{
    int n = g->laser_shots > 0 ? g->laser_shots : 1;
    int k, i;
    float cx = g->paddle_x + g->paddle_w_cur * 0.5f;
    float cy = g->paddle_y - 4.0f;
    if (g->t_laser <= 0.0f) return;
    audio_play(SFX_LASER);                /* 激光音效 */
    g->stat_lasers++;                     /* 统计：发射激光次数 */
    /* 扇形齐射：n 发均匀分布，中间那发垂直向上 */
    for (k = 0; k < n; k++) {
        float t = (n == 1) ? 0.0f : (2.0f * k / (n - 1) - 1.0f);  /* -1..1 */
        for (i = 0; i < MAX_LASERS; i++) {
            Laser *l = &g->lasers[i];
            if (l->active) continue;
            l->x = cx;
            l->y = cy;
            l->vx = t * 210.0f;       /* 侧向速度，形成扇形 */
            l->vy = -760.0f;
            l->active = 1;
            break;
        }
    }
}

/* 挡板竖直活动范围：上界=砖块区下沿+空隙，下界=屏幕底-挡板高-空隙。
   不允许挡板穿进砖块区，否则球会被夹死在砖与挡板之间。 */
static void paddle_y_bounds(const Game *g, float *lo, float *hi)
{
    float brick_bottom = (float)(g->brick_top + g->rows * g->brick_h);
    *lo = brick_bottom + g->ball_radius + 4.0f;
    *hi = (float)g->screen_h - g->paddle_h - 6.0f;
    if (*lo > *hi) *lo = *hi;
}

void game_set_paddle_mode(Game *g, int mode)
{
    g->paddle_mode = (mode == PADDLE_FREE) ? PADDLE_FREE : PADDLE_HORIZONTAL;
    if (g->paddle_mode == PADDLE_HORIZONTAL) {
        /* 切回水平模式：挡板回到屏幕底部 */
        g->paddle_target_y = (float)g->screen_h - 56.0f;
    }
    g->paddle_target_x = g->paddle_x;
}

/* 鼠标瞄准：把客户区坐标转成挡板中心目标位置。
   水平模式只取 X；自由模式 X/Y 都取。 */
void game_aim_paddle(Game *g, float mouse_x, float mouse_y)
{
    float max_x = (float)g->screen_w - g->paddle_w_cur;
    g->paddle_target_x = clampf(mouse_x - g->paddle_w_cur * 0.5f, 0.0f, max_x);
    if (g->paddle_mode == PADDLE_FREE) {
        float lo, hi;
        paddle_y_bounds(g, &lo, &hi);
        g->paddle_target_y = clampf(mouse_y - g->paddle_h * 0.5f, lo, hi);
    }
}

/* 键盘水平（兼容原操作） */
void game_move_paddle(Game *g, float dt, int dir)
{
    game_move_paddle_xy(g, dt, dir, 0);
}

/* 键盘水平+竖直：同时调整目标，让键盘与鼠标共用同一套平滑跟随 */
void game_move_paddle_xy(Game *g, float dt, int dx, int dy)
{
    float max_x = (float)g->screen_w - g->paddle_w_cur;
    if (dx) {
        g->paddle_target_x = clampf(g->paddle_target_x + dx * g->paddle_speed * dt,
                                    0.0f, max_x);
    }
    if (dy && g->paddle_mode == PADDLE_FREE) {
        float lo, hi;
        paddle_y_bounds(g, &lo, &hi);
        g->paddle_target_y = clampf(g->paddle_target_y + dy * g->paddle_speed * dt,
                                    lo, hi);
    }
}

/* 每帧把挡板朝目标平滑推进，避免鼠标瞬移穿过球。
   必须在球更新之前调用。 */
static void paddle_follow(Game *g, float dt)
{
    float max_step = PADDLE_FOLLOW_SPEED * dt;
    float dx = g->paddle_target_x - g->paddle_x;
    float dy = g->paddle_target_y - g->paddle_y;
    float max_x = (float)g->screen_w - g->paddle_w_cur;
    float lo, hi;

    if (dx >  max_step) dx =  max_step;
    if (dx < -max_step) dx = -max_step;
    if (dy >  max_step) dy =  max_step;
    if (dy < -max_step) dy = -max_step;
    g->paddle_x += dx;
    g->paddle_y += dy;

    paddle_y_bounds(g, &lo, &hi);
    g->paddle_x = clampf(g->paddle_x, 0.0f, max_x);
    g->paddle_y = clampf(g->paddle_y, lo, hi);
}

/* ---------------- 砖块命中 ---------------- */
static void hit_brick(Game *g, int row, int col)
{
    Level *lv = &g->levels[g->cur_level];
    Brick *bk = &lv->bricks[row][col];
    float bx = (float)(g->grid_x + col * g->brick_w);
    float by = (float)(g->brick_top + row * g->brick_h);
    float cx = bx + g->brick_w * 0.5f;
    float cy = by + g->brick_h * 0.5f;

    if (!bk->alive) return;

    bk->hp--;
    g->combo++;
    spawn_particles(g, cx, cy, bk->color, 8);
    if (g->shake < 3) g->shake++;
    audio_play_brick(g->combo);          /* 砖块音效：连击越高越亮 */

    if (bk->hp <= 0) {
        g->score += bk->score;           /* 只在击碎时计分，与击碎数一致 */
        bk->alive = 0;
        lv->brick_count--;
        g->stat_bricks++;                 /* 统计：击碎砖块 */
        try_drop_power(g, cx, cy, bk->drop_bonus);
        render_update_brick(g, row, col);
    } else {
        /* 受损砖块颜色变暗一档 */
        bk->color = ((bk->color & 0xFEFEFE) >> 1);
        render_update_brick(g, row, col);
    }
}

/* ---------------- 碰撞解算 ---------------- */
/* 挡板碰撞：挡板可上下移动后，球可能从上方、下方、左右侧面撞来。
   用穿透深度判定撞击面：
    - 上/下命中：按击球点控角度（经典手感），法向朝对应方向
    - 左/右命中：直接水平反弹
   无论哪种，都把球推出到挡板外，避免反复触发/粘连。 */
static void resolve_paddle_collision(Game *g, Ball *b)
{
    float px = g->paddle_x, py = g->paddle_y;
    float pw = g->paddle_w_cur, ph = g->paddle_h;
    float cx = px + pw * 0.5f, cy = py + ph * 0.5f;
    float rel, speed, ang;
    float overlap_x, overlap_y;

    if (!circle_rect(b->x, b->y, b->radius, px, py, pw, ph)) return;

    speed = sqrtf(b->vx * b->vx + b->vy * b->vy);

    /* 与矩形中心各轴的穿透深度：值小的一侧即撞击面 */
    overlap_x = b->radius + pw * 0.5f - fabsf(b->x - cx);
    overlap_y = b->radius + ph * 0.5f - fabsf(b->y - cy);

    if (overlap_x < overlap_y) {
        /* 左右侧面命中：水平反弹 */
        if (b->x < cx) {
            b->x = px - b->radius - 0.5f;
            b->vx = -fabsf(b->vx);
        } else {
            b->x = px + pw + b->radius + 0.5f;
            b->vx = fabsf(b->vx);
        }
    } else {
        /* 上/下命中：击球点决定出射角度 -1..1 → ±65° */
        rel = clampf((b->x - cx) / (pw * 0.5f), -1.0f, 1.0f);
        ang = rel * 1.13f;
        b->vx = sinf(ang) * speed;
        if (b->y < cy) {
            /* 从上方撞挡板顶面：向上弹 */
            b->vy = -fabsf(cosf(ang) * speed);
            b->y = py - b->radius - 0.5f;
        } else {
            /* 从下方撞挡板底面：向下弹 */
            b->vy = fabsf(cosf(ang) * speed);
            b->y = py + ph + b->radius + 0.5f;
        }
    }
    g->combo = 0;
    g->stat_blocks++;                     /* 统计：挡板挡球次数 */
    audio_play(SFX_PADDLE);               /* 挡板音效 */
}

static void resolve_brick_collision(Game *g, Ball *b)
{
    Level *lv = &g->levels[g->cur_level];
    int c0, c1, r0, r1, r, c;
    float radius = b->radius;

    /* 只检查球包围盒覆盖的少数砖块，不做全表扫描 */
    c0 = (int)((b->x - radius - g->grid_x) / g->brick_w);
    c1 = (int)((b->x + radius - g->grid_x) / g->brick_w);
    r0 = (int)((b->y - radius - g->brick_top) / g->brick_h);
    r1 = (int)((b->y + radius - g->brick_top) / g->brick_h);
    if (c0 < 0) c0 = 0;  if (c0 >= g->cols) c0 = g->cols - 1;
    if (c1 < 0) c1 = 0;  if (c1 >= g->cols) c1 = g->cols - 1;
    if (r0 < 0) r0 = 0;  if (r0 >= g->rows) r0 = g->rows - 1;
    if (r1 < 0) r1 = 0;  if (r1 >= g->rows) r1 = g->rows - 1;

    for (r = r0; r <= r1; r++) {
        for (c = c0; c <= c1; c++) {
            Brick *bk = &lv->bricks[r][c];
            float bx, by, overlap_x, overlap_y;
            if (!bk->alive) continue;
            bx = (float)(g->grid_x + c * g->brick_w);
            by = (float)(g->brick_top + r * g->brick_h);
            if (!circle_rect(b->x, b->y, radius, bx, by,
                             (float)g->brick_w, (float)g->brick_h)) continue;

            /* 用穿透深度决定反射轴，比读上一帧位置更稳 */
            overlap_x = radius + g->brick_w * 0.5f - fabsf(b->x - (bx + g->brick_w * 0.5f));
            overlap_y = radius + g->brick_h * 0.5f - fabsf(b->y - (by + g->brick_h * 0.5f));
            if (overlap_x < overlap_y) b->vx = -b->vx;
            else b->vy = -b->vy;

            hit_brick(g, r, c);
            return;                          /* 一帧只处理一块，避免抖动 */
        }
    }
}

/* ---------------- 主更新 ---------------- */
void game_update(Game *g, float dt)
{
    int i;

    /* 屏幕震动衰减 */
    if (g->shake > 0) g->shake--;

    /* 道具计时 */
    if (g->t_expand > 0.0f) {
        g->t_expand -= dt;
        if (g->t_expand <= 0.0f) {
            g->t_expand = 0.0f;
            g->paddle_w_cur = g->paddle_w;
            g->paddle_x = clampf(g->paddle_x, 0.0f, (float)g->screen_w - g->paddle_w_cur);
        }
    }
    if (g->t_laser > 0.0f) {
        g->t_laser -= dt;
        if (g->t_laser <= 0.0f) { g->t_laser = 0; g->laser_shots = 1; }
    }
    if (g->t_seal > 0.0f) {
        g->t_seal -= dt;
        if (g->t_seal < 0.0f) g->t_seal = 0.0f;
    }

    /* 粒子（永远更新，暂停时也有余韵） */
    for (i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &g->particles[i];
        if (!p->active) continue;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 260.0f * dt;
        p->life -= dt;
        if (p->life <= 0.0f) p->active = 0;
    }

    if (g->state == ST_CLEAR) {
        if (--g->clear_timer <= 0) {
            if (g->cur_level + 1 < g->level_count) {
                game_load_level(g, g->cur_level + 1);
            } else {
                g->state = ST_WIN;
            }
        }
        return;
    }
    if (g->state != ST_PLAY && g->state != ST_READY) {
        /* 非游戏态也让挡板追上目标，避免切回时突然跳动 */
        paddle_follow(g, dt);
        return;
    }

    /* 挡板先跟随目标，再更新球（保证碰撞用的是最新位置） */
    paddle_follow(g, dt);

    /* 道具下落 */
    for (i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *pu = &g->powerups[i];
        if (!pu->active) continue;
        pu->y += pu->vy * dt;
        /* 与挡板矩形相交则拾取 */
        if (pu->y + 12 >= g->paddle_y && pu->y <= g->paddle_y + g->paddle_h &&
            pu->x >= g->paddle_x - 8 && pu->x <= g->paddle_x + g->paddle_w_cur + 8) {
            apply_power(g, pu->type);
            pu->active = 0;
        } else if (pu->y > g->screen_h + 20) {
            pu->active = 0;
        }
    }

    /* 激光上行 */
    for (i = 0; i < MAX_LASERS; i++) {
        Laser *l = &g->lasers[i];
        int r, c;
        if (!l->active) continue;
        l->x += l->vx * dt;
        l->y += l->vy * dt;
        if (l->y < 0 || l->x < 0 || l->x > g->screen_w) { l->active = 0; continue; }
        /* 命中检测：激光所在砖块行 */
        r = (int)((l->y - g->brick_top) / g->brick_h);
        c = (int)((l->x - g->grid_x) / g->brick_w);
        if (r >= 0 && r < g->rows && c >= 0 && c < g->cols) {
            if (g->levels[g->cur_level].bricks[r][c].alive) {
                hit_brick(g, r, c);   /* 统一命中逻辑：计分/音效/击碎统计/掉落 */
                l->active = 0;
            }
        }
    }

    /* 球 */
    {
        float speed = g->ball_speed;
        for (i = 0; i < MAX_BALLS; i++) {
            Ball *b = &g->balls[i];
            if (!b->active) continue;

            if (b->stuck) {
                /* 跟随挡板 */
                b->x = g->paddle_x + g->paddle_w_cur * 0.5f;
                b->y = g->paddle_y - b->radius - 1.0f;
                continue;
            }

            b->x += b->vx * dt;
            b->y += b->vy * dt;

            /* 边界：左右墙 */
            if (b->x - b->radius < 0) {
                b->x = b->radius;  b->vx = fabsf(b->vx);
                audio_play(SFX_WALL);
            } else if (b->x + b->radius > g->screen_w) {
                b->x = g->screen_w - b->radius;  b->vx = -fabsf(b->vx);
                audio_play(SFX_WALL);
            }
            /* 顶部 */
            if (b->y - b->radius < 0) {
                b->y = b->radius;  b->vy = fabsf(b->vy);
                audio_play(SFX_WALL);
            }
            /* 底部封闭：撞底反弹，不掉球 */
            if (g->t_seal > 0.0f && b->y + b->radius >= g->screen_h) {
                b->y = g->screen_h - b->radius - 0.5f;
                b->vy = -fabsf(b->vy);
            }

            resolve_paddle_collision(g, b);
            resolve_brick_collision(g, b);

            /* 掉出底部 */
            if (b->y - b->radius > g->screen_h) {
                b->active = 0;
            }
        }
        g->ball_count = game_active_balls(g);

        /* 速度漂移补偿（反弹/分裂后保持恒定速率） */
        for (i = 0; i < MAX_BALLS; i++) {
            if (g->balls[i].active && !g->balls[i].stuck) {
                normalize_speed(&g->balls[i], speed);
            }
        }

        /* 全部球掉落 */
        if (g->ball_count == 0 && g->state == ST_PLAY) {
            audio_play(SFX_LOSE);             /* 掉球音效 */
            if (--g->lives_left > 0) {
                Ball *b = &g->balls[0];
                memset(b, 0, sizeof(*b));
                b->active = 1; b->stuck = 1;
                b->radius = g->ball_radius;
                b->x = g->paddle_x + g->paddle_w_cur * 0.5f;
                b->y = g->paddle_y - b->radius - 1.0f;
                g->ball_count = 1;
                g->state = ST_READY;
            } else {
                g->state = ST_OVER;
            }
        }
    }

    /* 过关判定 */
    if (g->state == ST_PLAY && g->levels[g->cur_level].brick_count <= 0) {
        g->state = ST_CLEAR;
        g->clear_timer = 90;
        g->score += 1000;
        audio_play(SFX_CLEAR);                /* 过关音效 */
    }

    /* 统计：本局游戏时长（PLAY 状态累计） */
    if (g->state == ST_PLAY) g->stat_time += dt;
}
