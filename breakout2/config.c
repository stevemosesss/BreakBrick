/* ============================================================
 * config.c —— 关卡 / 砖块 / 道具的数据驱动配置解析
 *
 * 设计目标：所有可调参数都在 levels.txt 里，改配置不用重编译。
 * 解析用 fgets + sscanf，逐行状态机，容错跳过未知行。
 * ============================================================ */
#include "breakout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ---------- 小工具 ---------- */
/* 去掉行首空白（原地返回新起点） */
static char *skip_ws(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    return s;
}

static DWORD hex_color(const char *s)
{
    unsigned r = 0, g = 0, b = 0;
    if (strlen(s) >= 6) {
        sscanf(s, "%2x%2x%2x", &r, &g, &b);
    }
    return (DWORD)((r << 16) | (g << 8) | b);
}

static int power_index(const char *s)
{
    static const char *names[] = {
        "EXPAND", "MULTI", "LASER", "LASER3", "LASER5",
        "LIFE", "SEAL", "SCORE"
    };
    int i;
    for (i = 0; i < PWR_COUNT; i++) {
        if (_stricmp(names[i], s) == 0) return i;
    }
    return -1;
}

/* 查找砖块定义下标（前置声明，供 config_defaults 使用） */
static int find_brick_def(const Game *g, char ch);

void config_defaults(Game *g)
{
    static const BrickDef db[] = {
        {'1', "黄砖",     1, 10, 0xFFD600,  0},
        {'2', "绿砖",     1, 15, 0x21E621,  0},
        {'3', "钢砖",     2, 30, 0x6B6B8C,  0},
        {'4', "奖励砖",   1, 20, 0xFF8C00, 25},
    };
    static const PowerDef pd[] = {
        { "加宽挡板", 22, 12.0f, 0x00C853, 'E' },
        { "多重球",   14,  0.0f, 0x00B8D4, 'M' },
        { "单发激光", 12, 14.0f, 0xF50057, 'L' },
        { "三向激光", 10, 14.0f, 0xFF4081, '3' },
        { "五向激光",  8, 14.0f, 0xE040FB, '5' },
        { "额外生命",  6,  0.0f, 0xFF5252, '+' },
        { "底部封闭", 14, 12.0f, 0x18FFFF, 'B' },
        { "得分",     14,  0.0f, 0xFFD600, '$' },
    };
    memset(g, 0, sizeof(*g));
    /* 关键：brick.def 必须初始化为 -1（空），否则 memset 的 0 会被当成“普通砖”，
       导致整个 16x16 数组都变成 phantom 砖块。 */
    {
        int li, r, c;
        for (li = 0; li < MAX_LEVELS; li++) {
            for (r = 0; r < MAX_ROWS; r++) {
                for (c = 0; c < MAX_COLS; c++) {
                    g->levels[li].bricks[r][c].def = -1;
                }
            }
        }
    }
    g->screen_w = 900;  g->screen_h = 640;
    g->cols = 70;       g->rows = 24;
    g->brick_w = 12;    g->brick_h = 10;    g->brick_top = 84;
    g->paddle_w = 90;   g->paddle_h = 10;   g->paddle_speed = 620.0f;
    g->ball_radius = 4; g->ball_speed = 340.0f;
    g->lives = 3;
    g->drop_rate = 16;
    g->paddle_mode = PADDLE_MODE_DEFAULT;
    memcpy(g->brick_defs, db, sizeof(db));
    g->brick_def_count = (int)(sizeof(db) / sizeof(db[0]));
    memcpy(g->power_defs, pd, sizeof(pd));
    g->power_weight_total = 100;

    /* 内置兜底关卡：levels.txt 缺失时游戏仍可玩 */
    {
        static const char *rows[] = {
            "11111111111111111111111111111111111111111111111111111111111111111111",
            "12222222222222222222222222222222222222222222222222222222222222222221",
            "12333333333333333333333333333333333333333333333333333333333333333321",
            "12222222222222222222222222222222222222222222222222222222222222222221",
            "11111111111111111111111111111111111111111111111111111111111111111111"
        };
        Level *lv = &g->levels[0];
        int r, c;
        strncpy(lv->name, "内置关卡", MAX_NAME - 1);
        g->cols = 70;  g->rows = 5;
        for (r = 0; r < 5; r++) {
            for (c = 0; c < 70; c++) {
                char ch = rows[r][c];
                int di = find_brick_def(g, ch);
                if (di < 0) continue;
                lv->bricks[r][c].def = di;
                lv->bricks[r][c].hp = g->brick_defs[di].hp;
                lv->bricks[r][c].score = g->brick_defs[di].score;
                lv->bricks[r][c].color = g->brick_defs[di].color;
                lv->bricks[r][c].drop_bonus = g->brick_defs[di].drop_bonus;
                lv->bricks[r][c].alive = 1;
                lv->brick_count++;
            }
        }
        g->level_count = 1;
    }
}

/* 查找砖块定义下标 */
static int find_brick_def(const Game *g, char ch)
{
    int i;
    for (i = 0; i < g->brick_def_count; i++) {
        if (g->brick_defs[i].ch == ch) return i;
    }
    return -1;
}

int config_load(Game *g, const char *path)
{
    FILE *fp;
    char line[512];
    int level_open = -1;   /* 当前正在读取的关卡下标，-1 = 不在关卡块中 */
    int row = 0;
    int ok = 1;
    int brick_from_file = 0;   /* 第一个 BRICK 行到来时清掉内置定义 */

    config_defaults(g);

    fp = fopen(path, "r");
    if (!fp) {
        /* 配置不存在时直接用内置关卡，保证游戏总能启动 */
        return 0;
    }

    /* 配置文件存在：清空内置关卡，准备读入文件里的 LEVEL */
    {
        int li, r, c;
        memset(&g->levels[0], 0, sizeof(Level));
        for (li = 0; li < MAX_LEVELS; li++) {
            for (r = 0; r < MAX_ROWS; r++) {
                for (c = 0; c < MAX_COLS; c++) {
                    g->levels[li].bricks[r][c].def = -1;
                }
            }
        }
        g->level_count = 0;
    }

    while (fgets(line, sizeof(line), fp)) {
        char *p = skip_ws(line);
        char *kw, *arg;
        int n;

        if (*p == 0 || *p == '#' || *p == ';') continue;

        /* 去掉行尾换行 */
        n = (int)strlen(p);
        while (n > 0 && (p[n-1] == '\n' || p[n-1] == '\r')) p[--n] = 0;
        if (n == 0) continue;

        /* ---- 关卡块内部：逐行读取砖块网格 ---- */
        if (level_open >= 0) {
            Level *lv = &g->levels[level_open];
            int c;
            if (_stricmp(p, "END") == 0) {
                lv->rows = row;
                level_open = -1;
                continue;
            }
            if (row >= MAX_ROWS) continue;
            for (c = 0; c < MAX_COLS && p[c]; c++) {
                char ch = p[c];
                int di;
                if (ch == '.' || ch == ' ') continue;      /* 空 */
                di = find_brick_def(g, ch);
                if (di < 0) continue;                       /* 未知字符跳过 */
                if (c >= lv->cols) lv->cols = c + 1;
                lv->bricks[row][c].def = di;
                lv->bricks[row][c].hp = g->brick_defs[di].hp;
                lv->bricks[row][c].score = g->brick_defs[di].score;
                lv->bricks[row][c].color = g->brick_defs[di].color;
                lv->bricks[row][c].drop_bonus = g->brick_defs[di].drop_bonus;
                lv->bricks[row][c].alive = 1;
                lv->brick_count++;
            }
            row++;
            continue;
        }

        /* ---- 全局指令 ---- */
        kw = p;
        arg = strchr(p, ' ');
        if (arg) { *arg = 0; arg = skip_ws(arg + 1); }
        else arg = p + strlen(p);

        if (_stricmp(kw, "SCREEN") == 0) {
            sscanf(arg, "%d %d", &g->screen_w, &g->screen_h);
        } else if (_stricmp(kw, "GRID") == 0) {
            sscanf(arg, "%d %d %d %d %d", &g->cols, &g->rows,
                   &g->brick_w, &g->brick_h, &g->brick_top);
        } else if (_stricmp(kw, "PADDLE") == 0) {
            sscanf(arg, "%f %f %f", &g->paddle_w, &g->paddle_h, &g->paddle_speed);
        } else if (_stricmp(kw, "BALL") == 0) {
            sscanf(arg, "%f %f", &g->ball_radius, &g->ball_speed);
        } else if (_stricmp(kw, "LIVES") == 0) {
            sscanf(arg, "%d", &g->lives);
        } else if (_stricmp(kw, "DROP") == 0) {
            sscanf(arg, "%d", &g->drop_rate);
            if (g->drop_rate < 0) g->drop_rate = 0;
            if (g->drop_rate > 100) g->drop_rate = 100;
        } else if (_stricmp(kw, "BRICK") == 0) {
            char ch[8], name[MAX_NAME], color[32];
            int hp, score, bonus;
            if (!brick_from_file) {
                g->brick_def_count = 0;      /* 文件定义覆盖内置默认，不追加 */
                brick_from_file = 1;
            }
            if (g->brick_def_count >= MAX_BRICK_DEFS) continue;
            if (sscanf(arg, "%7s %63s %d %d %31s %d",
                       ch, name, &hp, &score, color, &bonus) == 6) {
                BrickDef *d = &g->brick_defs[g->brick_def_count++];
                d->ch = ch[0];
                strncpy(d->name, name, MAX_NAME - 1);
                d->hp = hp;  d->score = score;
                d->color = hex_color(color);
                d->drop_bonus = bonus;
            }
        } else if (_stricmp(kw, "POWER") == 0) {
            char key[32], name[MAX_NAME], color[32], letter[8];
            int weight, dur;
            int pi;
            if (sscanf(arg, "%31s %63s %d %d %31s %7s",
                       key, name, &weight, &dur, color, letter) == 6) {
                pi = power_index(key);
                if (pi >= 0) {
                    PowerDef *d = &g->power_defs[pi];
                    strncpy(d->name, name, MAX_NAME - 1);
                    d->weight = weight < 0 ? 0 : weight;
                    d->duration = (float)dur;
                    d->color = hex_color(color);
                    d->letter = letter[0];
                }
            }
        } else if (_stricmp(kw, "LEVEL") == 0) {
            if (g->level_count >= MAX_LEVELS) continue;
            strncpy(g->levels[g->level_count].name, arg, MAX_NAME - 1);
            level_open = g->level_count++;
            row = 0;
        }
    }
    fclose(fp);

    /* 重新统计道具权重；权重全为 0 时禁用掉落 */
    g->power_weight_total = 0;
    {
        int i;
        for (i = 0; i < PWR_COUNT; i++) {
            g->power_weight_total += g->power_defs[i].weight;
        }
    }

    if (g->level_count == 0) game_load_level(g, 0);
    return ok;
}

/* ============================================================
 * config_save —— 把当前内存里的关卡写回 levels.txt
 * 只重写 LEVEL 段，保留文件里手写的参数与注释。
 * 策略：读入原文件，遇到 LEVEL 区块整段替换，其余原样拷贝。
 * ============================================================ */
int config_save(const Game *g, const char *path)
{
    FILE *fin, *fout;
    char line[512];
    char tmp[MAX_PATH];
    int in_level = 0;
    int written = 0;
    int r, c, li;

    fin = fopen(path, "r");
    if (!fin) return 0;

    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    fout = fopen(tmp, "w");
    if (!fout) { fclose(fin); return 0; }

    while (fgets(line, sizeof(line), fin)) {
        char *p = skip_ws(line);
        if (!in_level && (*p == 'L' || *p == 'l')) {
            if (strncmp(p, "LEVEL", 5) == 0 &&
                (isspace((unsigned char)p[5]) || p[5] == 0)) {
                /* 到达第一个 LEVEL：先写入内存中全部关卡，然后跳过源文件所有关卡 */
                in_level = 1;
                for (li = 0; li < g->level_count; li++) {
                    const Level *lv = &g->levels[li];
                    fprintf(fout, "\nLEVEL %s\n", lv->name[0] ? lv->name : "未命名关卡");
                    for (r = 0; r < lv->rows; r++) {
                        for (c = 0; c < lv->cols; c++) {
                            int di = lv->bricks[r][c].def;
                            fputc((di >= 0 && di < g->brick_def_count)
                                  ? g->brick_defs[di].ch : '.', fout);
                        }
                        fputc('\n', fout);
                    }
                    fprintf(fout, "END\n");
                    written++;
                }
                continue;
            }
        }
        if (!in_level) fputs(line, fout);
        /* in_level 时丢弃源文件的关卡行（含注释），直到文件结束 */
    }

    fclose(fin);
    fclose(fout);

    if (!written) { remove(tmp); return 0; }
    if (remove(path) != 0) { remove(tmp); return 0; }
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}
