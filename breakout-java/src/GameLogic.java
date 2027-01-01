import java.util.Random;

/* ============================================================
 * GameLogic.java —— 游戏核心逻辑（对应 C 版 game.c）
 * 固定步长 125Hz；对象池；碰撞用穿透深度 + 平方距离。
 * ============================================================ */
final class GameLogic {
    private static final Random RND = new Random();
    private static Audio audio = Audio.instance();

    private GameLogic() {}

    /* ---------- 工具 ---------- */
    private static float clamp(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
    private static int clampI(int v, int lo, int hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
    private static boolean circleRect(float cx, float cy, float r,
                                      float rx, float ry, float rw, float rh) {
        float nx = clamp(cx, rx, rx + rw);
        float ny = clamp(cy, ry, ry + rh);
        float dx = cx - nx, dy = cy - ny;
        return dx * dx + dy * dy <= r * r;
    }
    private static void normalizeSpeed(Ball b, float speed) {
        double sq = b.vx * b.vx + b.vy * b.vy;
        if (sq < 1e-6) { b.vx = speed; b.vy = 0; return; }
        double inv = speed / Math.sqrt(sq);
        b.vx *= inv; b.vy *= inv;
    }

    /* 场地左右边界 = 砖块分布区左右（球与挡板共用，保证运动空间与砖一致） */
    private static float arenaLeft(Game g)  { return g.gridX; }
    private static float arenaRight(Game g) { return g.gridX + g.cols * g.brickW; }

    /* ---------- 首页 / 编辑器 ---------- */
    static void enterMenu(Game g) {
        g.state = State.MENU;
        g.menuSel = 0;
    }

    static void enterEditor(Game g) {
        g.state = State.EDITOR;
        g.edLevel = g.curLevel;
        if (g.edLevel >= g.levelCount) g.edLevel = g.levelCount - 1;
        if (g.edLevel < 0) g.edLevel = 0;
        g.edRow = 0; g.edCol = 0; g.edBrush = 1; g.edDirty = 0;
        g.edMsg = "方向键移动  1-4选砖  0擦除  空格放置  Enter保存  Esc返回";
    }

    static void editorMove(Game g, int dr, int dc) {
        Level lv = g.levels[g.edLevel];
        int maxr = lv.rows > 0 ? lv.rows - 1 : 0;
        int maxc = lv.cols > 0 ? lv.cols - 1 : 0;
        g.edRow = clampI(g.edRow + dr, 0, maxr);
        g.edCol = clampI(g.edCol + dc, 0, maxc);
    }

    static void editorSetBrush(Game g, int b) {
        g.edBrush = clampI(b, 0, g.brickDefCount);
    }

    static void editorPaint(Game g, int row, int col, boolean erase) {
        if (g.levelCount <= 0) return;
        Level lv = g.levels[g.edLevel];
        if (row < 0 || row >= lv.rows || col < 0 || col >= lv.cols) return;
        Brick bk = lv.bricks[row][col];

        if (erase || g.edBrush == 0) {
            if (bk.def >= 0 && bk.alive) lv.brickCount--;
            bk.def = -1; bk.hp = 0; bk.score = 0; bk.color = 0;
            bk.dropBonus = 0; bk.alive = false;
        } else {
            int di = g.edBrush - 1;
            if (di < 0 || di >= g.brickDefCount) return;
            if (bk.def < 0 || !bk.alive) lv.brickCount++;
            BrickDef d = g.brickDefs[di];
            bk.def = di; bk.hp = d.hp; bk.score = d.score;
            bk.color = d.color; bk.dropBonus = d.dropBonus; bk.alive = true;
        }
        g.edDirty = 1;
        g.edRow = row; g.edCol = col;
    }

    static void editorSwitchLevel(Game g, int delta) {
        if (g.levelCount <= 0) return;
        g.edLevel = clampI(g.edLevel + delta, 0, g.levelCount - 1);
        g.edRow = 0; g.edCol = 0;
    }

    static void editorSave(Game g) {
        g.edMsg = Config.save(g, "levels.txt")
            ? "已保存到 levels.txt" : "保存失败：检查 levels.txt 是否可写";
        if (g.edMsg.startsWith("已保存")) g.edDirty = 0;
    }

    /* ---------- 关卡 ---------- */
    static void loadLevel(Game g, int index) {
        if (g.levelCount <= 0) return;
        index = clampI(index, 0, g.levelCount - 1);
        g.curLevel = index;
        Level lv = g.levels[index];

        // 从定义恢复砖块（支持重玩）
        lv.brickCount = 0;
        for (int r = 0; r < Const.MAX_ROWS; r++) {
            for (int c = 0; c < Const.MAX_COLS; c++) {
                Brick bk = lv.bricks[r][c];
                if (bk.def < 0) continue;
                BrickDef d = g.brickDefs[bk.def];
                bk.hp = d.hp; bk.alive = true;
                lv.brickCount++;
            }
        }

        // 重置动态实体
        for (Ball b : g.balls) { b.active = false; b.stuck = false; b.vx = b.vy = 0; }
        for (PowerUp p : g.powerups) p.active = false;
        for (Particle p : g.particles) p.active = false;
        for (Laser l : g.lasers) l.active = false;
        g.ballCount = 0;
        g.tExpand = g.tLaser = g.tSeal = 0;
        g.tRadiate = g.tSpawn = 0;
        g.radiateAcc = g.spawnAcc = 0;
        g.laserShots = 1;
        g.combo = 0; g.shake = 0;

        // 网格居中
        float gridW = (float) g.cols * g.brickW;
        g.gridX = Math.max(0, (int) ((g.screenW - gridW) * 0.5f));

        // 挡板 / 球复位（在场地内居中）
        g.paddleWCur = g.paddleW;
        g.paddleX = (arenaLeft(g) + arenaRight(g) - g.paddleWCur) * 0.5f;
        g.paddleY = g.screenH - 56;
        g.paddleTargetX = g.paddleX; g.paddleTargetY = g.paddleY;

        Ball b = g.balls[0];
        b.active = true; b.stuck = true; b.radius = g.ballRadius;
        b.x = g.paddleX + g.paddleWCur * 0.5f;
        b.y = g.paddleY - b.radius - 1;
        b.vx = b.vy = 0;
        g.ballCount = 1;
        g.ballAlloc = 1;      // balls[0] 已占，分配游标指向下一槽
        g.state = State.READY;
    }

    static void start(Game g) {
        g.score = 0;
        g.livesLeft = g.lives;
        g.curLevel = 0;
        g.statPowerups = g.statBlocks = g.statBricks = g.statLasers = 0;
        g.statTime = 0;
        loadLevel(g, 0);
    }

    static void launch(Game g) {
        if (g.state != State.READY) return;
        for (Ball b : g.balls) {
            if (b.active && b.stuck) {
                b.stuck = false;
                b.vx = g.ballSpeed * 0.42f;
                b.vy = -g.ballSpeed * 0.91f;
                normalizeSpeed(b, g.ballSpeed);
            }
        }
        g.state = State.PLAY;
    }

    static int activeBalls(Game g) {
        int n = 0;
        for (Ball b : g.balls) if (b.active) n++;
        return n;
    }

    /* ---------- 粒子 ---------- */
    private static void spawnParticles(Game g, float x, float y, int color, int n) {
        int made = 0;
        for (int i = 0; i < Const.MAX_PARTICLES && made < n; i++) {
            Particle p = g.particles[i];
            if (p.active) continue;
            double a = RND.nextDouble() * 2 * Math.PI;
            float sp = 40 + RND.nextInt(120);
            p.x = x; p.y = y;
            p.vx = (float) (Math.cos(a) * sp);
            p.vy = (float) (Math.sin(a) * sp);
            p.life = 0.35f + RND.nextInt(30) / 100f;
            p.color = color;
            p.size = 2 + RND.nextInt(3);
            p.active = true;
            made++;
        }
    }

    /* ---------- 道具 ---------- */
    private static int pickPowerType(Game g) {
        int total = g.powerWeightTotal, acc = 0;
        if (total <= 0) return -1;
        int r = RND.nextInt(total);
        for (int i = 0; i < Const.PWR_COUNT; i++) {
            acc += g.powerDefs[i].weight;
            if (r < acc) return i;
        }
        return Const.PWR_COUNT - 1;
    }

    private static void tryDropPower(Game g, float x, float y, int bonus) {
        int chance = g.dropRate + bonus;
        if (chance <= 0) return;
        if (RND.nextInt(100) >= chance) return;
        int type = pickPowerType(g);
        if (type < 0) return;
        for (PowerUp pu : g.powerups) {
            if (pu.active) continue;
            pu.x = x; pu.y = y; pu.vy = 120;
            pu.type = type; pu.active = true;
            return;
        }
    }

    /* 用分配游标取一个空球槽，O(1) 摊销。
       球数上限提到 1024 后，原来「从下标 0 线性扫空槽」在一次加球道具里
       会退化成 O(n²)（如平方道具一次加近千球 → 上百万次迭代，明显卡顿）。
       游标环形前进并跳过已占用槽；loadLevel / 掉球重生时重置为 1
       （balls[0] 恒为主球）。 */
    private static Ball allocBall(Game g) {
        for (int scanned = 0; scanned < Const.MAX_BALLS; scanned++) {
            int idx = g.ballAlloc;
            if (++g.ballAlloc >= Const.MAX_BALLS) g.ballAlloc = 0;
            Ball b = g.balls[idx];
            if (!b.active) { b.active = true; return b; }
        }
        return null;                                   // 全满
    }

    /* 从当前某个活动球克隆 count 个新球，速度做扇形分散，受 MAX_BALLS 上限约束。
       返回实际克隆数。所有"增加小球"道具共用此函数，避免速度/角度不一致。 */
    private static int cloneBalls(Game g, int count) {
        if (count <= 0) return 0;
        Ball src = null;
        for (Ball b : g.balls) {
            if (b.active && !b.stuck) { src = b; break; }
        }
        if (src == null) return 0;                     // 全是粘连球（未发球）

        int limit = Math.min(count, Const.MAX_BALLS - activeBalls(g));
        int made = 0;
        for (int k = 0; k < limit; k++) {
            Ball nb = allocBall(g);
            if (nb == null) break;
            nb.x = src.x; nb.y = src.y; nb.radius = src.radius;
            nb.stuck = false;
            /* 交替正负、逐次加大偏角，形成扇形而不是重叠 */
            float sign = (k % 2 == 0) ? 1f : -1f;
            nb.vy = -Math.abs(src.vy);
            nb.vx = src.vx + sign * (38f + k * 11f);
            normalizeSpeed(nb, g.ballSpeed);
            made++;
        }
        return made;
    }

    /* 镜像分裂：对每个活动球生成一个反向飞行的镜像球（球数翻倍）。
       先快照调用时刻的活动球：否则新生成的镜像球也是 active，会被后续
       遍历当源球反复镜像，导致夹在空槽间的源球漏镜像、部分球被镜像多次。 */
    private static int mirrorBalls(Game g) {
        Ball[] srcs = new Ball[activeBalls(g)];
        int s = 0;
        for (Ball b : g.balls) if (b.active && !b.stuck) srcs[s++] = b;
        int made = 0;
        for (int i = 0; i < s; i++) {
            Ball src = srcs[i];
            Ball nb = allocBall(g);
            if (nb == null) break;
            nb.x = src.x; nb.y = src.y; nb.radius = src.radius;
            nb.stuck = false;
            nb.vx = -src.vx; nb.vy = -src.vy;          // 完全镜像，背向飞出
            normalizeSpeed(nb, g.ballSpeed);
            made++;
        }
        return made;
    }

    /* 辐射/孢子：周期性从场地底部随机位置向上抛出一个新球 */
    private static void spawnRadiatedBall(Game g) {
        if (activeBalls(g) >= Const.MAX_BALLS) return;
        Ball nb = allocBall(g);
        if (nb == null) return;
        nb.stuck = false; nb.radius = g.ballRadius;
        nb.x = g.gridX + 20 + RND.nextInt(Math.max(1, g.cols * g.brickW - 40));
        nb.y = g.screenH - 30;
        float ang = (float) ((RND.nextDouble() - 0.5) * 1.6);  // 近垂直向上
        nb.vx = (float) (Math.sin(ang) * g.ballSpeed);
        nb.vy = -(float) (Math.cos(ang) * g.ballSpeed);
        normalizeSpeed(nb, g.ballSpeed);
    }

    static void applyPower(Game g, int type) {
        switch (type) {
            case 0: // MULTI 多重球 ×2
                cloneBalls(g, activeBalls(g));
                break;
            case 1: // LASER
            case 2: // LASER3
            case 3: { // LASER5
                g.tLaser = g.powerDefs[type].duration;
                int shots = type == 3 ? 5 : (type == 2 ? 3 : 1);
                if (shots > g.laserShots) g.laserShots = shots;
                break;
            }
            case 4: // LIFE
                g.livesLeft++;
                break;
            case 5: // SEAL
                g.tSeal = g.powerDefs[type].duration;
                break;
            case 6: // PLUS3
                cloneBalls(g, 3);
                break;
            case 7: { // MUL3
                int n = activeBalls(g);
                cloneBalls(g, n * 2);
                break;
            }
            case 8: { // SQ2
                int n = activeBalls(g);
                cloneBalls(g, n * (n - 1));
                break;
            }
            case 9: // PLUS5
                cloneBalls(g, 5);
                break;
            case 10: { // MUL4
                int n = activeBalls(g);
                cloneBalls(g, n * 3);
                break;
            }
            case 11: // SPLIT 镜像分裂（翻倍，反向飞）
                mirrorBalls(g);
                break;
            case 12: // RADIATE 辐射：持续产球
                g.tRadiate = g.powerDefs[type].duration;
                g.radiateAcc = 0;
                break;
            case 13: // SPAWN 孢子：持续产球（更慢）
                g.tSpawn = g.powerDefs[type].duration;
                g.spawnAcc = 0;
                break;
            default:
                break;
        }
        g.statPowerups++;
        audio.play(Const.SFX_POWERUP);
        spawnParticles(g, g.paddleX + g.paddleWCur * 0.5f, g.paddleY,
                       g.powerDefs[type].color, 18);
    }

    static void fireLaser(Game g) {
        if (g.tLaser <= 0) return;
        int n = g.laserShots > 0 ? g.laserShots : 1;
        float cx = g.paddleX + g.paddleWCur * 0.5f;
        float cy = g.paddleY - 4;
        audio.play(Const.SFX_LASER);
        g.statLasers++;
        for (int k = 0; k < n; k++) {
            float t = (n == 1) ? 0f : (2f * k / (n - 1) - 1f);
            for (Laser l : g.lasers) {
                if (l.active) continue;
                l.x = cx; l.y = cy;
                l.vx = t * 210; l.vy = -760;
                l.active = true;
                break;
            }
        }
    }

    /* ---------- 砖块命中 ---------- */
    private static void hitBrick(Game g, int row, int col) {
        Level lv = g.levels[g.curLevel];
        Brick bk = lv.bricks[row][col];
        if (!bk.alive) return;

        float cx = g.gridX + col * g.brickW + g.brickW * 0.5f;
        float cy = g.brickTop + row * g.brickH + g.brickH * 0.5f;
        bk.hp--;
        g.combo++;
        spawnParticles(g, cx, cy, bk.color, 8);
        if (g.shake < 3) g.shake++;
        audio.playBrick(g.combo);

        if (bk.hp <= 0) {
            g.score += bk.score;     // 只在击碎时计分，与击碎数一致
            bk.alive = false;
            lv.brickCount--;
            g.statBricks++;
            tryDropPower(g, cx, cy, bk.dropBonus);
        } else {
            bk.color = (bk.color & 0xFEFEFE) >>> 1;
        }
    }

    /* ---------- 碰撞 ---------- */
    private static void resolvePaddle(Game g, Ball b) {
        float px = g.paddleX, py = g.paddleY;
        float pw = g.paddleWCur, ph = g.paddleH;
        float cx = px + pw * 0.5f, cy = py + ph * 0.5f;
        if (!circleRect(b.x, b.y, b.radius, px, py, pw, ph)) return;

        float speed = (float) Math.sqrt(b.vx * b.vx + b.vy * b.vy);
        float overlapX = b.radius + pw * 0.5f - Math.abs(b.x - cx);
        float overlapY = b.radius + ph * 0.5f - Math.abs(b.y - cy);

        if (overlapX < overlapY) {
            if (b.x < cx) { b.x = px - b.radius - 0.5f; b.vx = -Math.abs(b.vx); }
            else { b.x = px + pw + b.radius + 0.5f; b.vx = Math.abs(b.vx); }
        } else {
            float rel = clamp((b.x - cx) / (pw * 0.5f), -1, 1);
            float ang = rel * 1.13f;
            b.vx = (float) (Math.sin(ang) * speed);
            if (b.y < cy) {
                b.vy = -(float) (Math.abs(Math.cos(ang)) * speed);
                b.y = py - b.radius - 0.5f;
            } else {
                b.vy = (float) (Math.abs(Math.cos(ang)) * speed);
                b.y = py + ph + b.radius + 0.5f;
            }
        }
        g.combo = 0;
        g.statBlocks++;
        audio.play(Const.SFX_PADDLE);
    }

    private static void resolveBricks(Game g, Ball b) {
        Level lv = g.levels[g.curLevel];
        float r = b.radius;
        int c0 = (int) ((b.x - r - g.gridX) / g.brickW);
        int c1 = (int) ((b.x + r - g.gridX) / g.brickW);
        int r0 = (int) ((b.y - r - g.brickTop) / g.brickH);
        int r1 = (int) ((b.y + r - g.brickTop) / g.brickH);
        c0 = clampI(c0, 0, g.cols - 1); c1 = clampI(c1, 0, g.cols - 1);
        r0 = clampI(r0, 0, g.rows - 1); r1 = clampI(r1, 0, g.rows - 1);

        for (int row = r0; row <= r1; row++) {
            for (int col = c0; col <= c1; col++) {
                Brick bk = lv.bricks[row][col];
                if (!bk.alive) continue;
                float bx = g.gridX + col * g.brickW;
                float by = g.brickTop + row * g.brickH;
                if (!circleRect(b.x, b.y, r, bx, by, g.brickW, g.brickH)) continue;
                float ox = r + g.brickW * 0.5f - Math.abs(b.x - (bx + g.brickW * 0.5f));
                float oy = r + g.brickH * 0.5f - Math.abs(b.y - (by + g.brickH * 0.5f));
                if (ox < oy) b.vx = -b.vx; else b.vy = -b.vy;
                hitBrick(g, row, col);
                return;   // 一帧只处理一块
            }
        }
    }

    /* ---------- 挡板跟随（鼠标目标） ---------- */
    static void aimPaddle(Game g, float mx, float my) {
        g.paddleTargetX = mx - g.paddleWCur * 0.5f;
        if (g.paddleMode == Const.PADDLE_FREE) {
            g.paddleTargetY = my - g.paddleH * 0.5f;
        }
    }

    private static void paddleFollow(Game g, float dt) {
        // 水平
        float dx = g.paddleTargetX - g.paddleX;
        float maxStep = Const.PADDLE_FOLLOW_SPEED * dt;
        g.paddleX += clamp(dx, -maxStep, maxStep);
        g.paddleX = clamp(g.paddleX, arenaLeft(g), arenaRight(g) - g.paddleWCur);

        // 竖直（仅自由模式）
        if (g.paddleMode == Const.PADDLE_FREE) {
            float dy = g.paddleTargetY - g.paddleY;
            g.paddleY += clamp(dy, -maxStep, maxStep);
            float lo = g.brickTop + g.rows * g.brickH + 8;  // 不进入砖块区
            float hi = g.screenH - g.paddleH - 4;
            if (lo > hi) lo = hi;
            g.paddleY = clamp(g.paddleY, lo, hi);
        } else {
            g.paddleY = g.screenH - 56;
        }
    }

    static void movePaddle(Game g, float dt, int dirX, int dirY) {
        if (dirX != 0) {
            g.paddleTargetX = clamp(g.paddleTargetX + dirX * g.paddleSpeed * dt,
                                    arenaLeft(g), arenaRight(g) - g.paddleWCur);
        }
        if (dirY != 0 && g.paddleMode == Const.PADDLE_FREE) {
            g.paddleTargetY = clamp(g.paddleTargetY + dirY * g.paddleSpeed * dt,
                                    g.brickTop + g.rows * g.brickH + 8,
                                    g.screenH - g.paddleH - 4);
        }
    }

    static void setPaddleMode(Game g, int mode) {
        g.paddleMode = (mode == Const.PADDLE_FREE) ? Const.PADDLE_FREE : Const.PADDLE_HORIZONTAL;
        if (g.paddleMode == Const.PADDLE_HORIZONTAL) g.paddleTargetY = g.screenH - 56;
        g.paddleTargetX = g.paddleX;
    }

    /* ---------- 主更新 ---------- */
    static void update(Game g, float dt) {
        if (g.shake > 0) g.shake--;

        // 道具计时
        if (g.tExpand > 0) {
            g.tExpand -= dt;
            if (g.tExpand <= 0) {
                g.tExpand = 0;
                g.paddleWCur = g.paddleW;
                g.paddleX = clamp(g.paddleX, arenaLeft(g), arenaRight(g) - g.paddleWCur);
            }
        }
        if (g.tLaser > 0) {
            g.tLaser -= dt;
            if (g.tLaser <= 0) { g.tLaser = 0; g.laserShots = 1; }
        }
        if (g.tSeal > 0) g.tSeal = Math.max(0, g.tSeal - dt);

        // 辐射 / 孢子：持续期间周期性产球
        if (g.tRadiate > 0) {
            g.tRadiate = Math.max(0, g.tRadiate - dt);
            g.radiateAcc += dt;
            if (g.radiateAcc >= 0.65f) { g.radiateAcc -= 0.65f; spawnRadiatedBall(g); }
        }
        if (g.tSpawn > 0) {
            g.tSpawn = Math.max(0, g.tSpawn - dt);
            g.spawnAcc += dt;
            if (g.spawnAcc >= 0.9f) { g.spawnAcc -= 0.9f; spawnRadiatedBall(g); }
        }

        // 粒子（永远更新）
        for (Particle p : g.particles) {
            if (!p.active) continue;
            p.x += p.vx * dt; p.y += p.vy * dt;
            p.vy += 260 * dt; p.life -= dt;
            if (p.life <= 0) p.active = false;
        }

        if (g.state == State.CLEAR) {
            if (--g.clearTimer <= 0) {
                if (g.curLevel + 1 < g.levelCount) loadLevel(g, g.curLevel + 1);
                else g.state = State.WIN;
            }
            return;
        }
        if (g.state != State.PLAY && g.state != State.READY) {
            paddleFollow(g, dt);
            return;
        }

        paddleFollow(g, dt);

        // 道具下落
        for (PowerUp pu : g.powerups) {
            if (!pu.active) continue;
            pu.y += pu.vy * dt;
            if (pu.y + 12 >= g.paddleY && pu.y <= g.paddleY + g.paddleH &&
                pu.x >= g.paddleX - 8 && pu.x <= g.paddleX + g.paddleWCur + 8) {
                applyPower(g, pu.type);
                pu.active = false;
            } else if (pu.y > g.screenH + 20) {
                pu.active = false;
            }
        }

        // 激光上行
        for (Laser l : g.lasers) {
            if (!l.active) continue;
            l.x += l.vx * dt; l.y += l.vy * dt;
            if (l.y < 0 || l.x < 0 || l.x > g.screenW) { l.active = false; continue; }
            int row = (int) ((l.y - g.brickTop) / g.brickH);
            int col = (int) ((l.x - g.gridX) / g.brickW);
            if (row >= 0 && row < g.rows && col >= 0 && col < g.cols) {
                if (g.levels[g.curLevel].bricks[row][col].alive) {
                    hitBrick(g, row, col);
                    l.active = false;
                }
            }
        }

        // 球
        float speed = g.ballSpeed;
        for (Ball b : g.balls) {
            if (!b.active) continue;
            if (b.stuck) {
                b.x = g.paddleX + g.paddleWCur * 0.5f;
                b.y = g.paddleY - b.radius - 1;
                continue;
            }
            b.x += b.vx * dt; b.y += b.vy * dt;

            /* 运动区边界：球心可达范围 = [arenaLeft+r, arenaRight-r] × [r, ...]。
               leftWall/rightWall/ceiling 已经是「球心」的合法极值（已含半径），
               必须直接与球心比较；若再减一次半径会提前一个半径反弹并产生位置跳变。 */
            float leftWall = arenaLeft(g) + b.radius;
            float rightWall = arenaRight(g) - b.radius;
            float ceiling = b.radius;
            if (b.x < leftWall)      { b.x = leftWall;  b.vx =  Math.abs(b.vx); audio.play(Const.SFX_WALL); }
            else if (b.x > rightWall){ b.x = rightWall; b.vx = -Math.abs(b.vx); audio.play(Const.SFX_WALL); }
            if (b.y < ceiling)       { b.y = ceiling;   b.vy =  Math.abs(b.vy); audio.play(Const.SFX_WALL); }

            if (g.tSeal > 0 && b.y + b.radius >= g.screenH) {
                b.y = g.screenH - b.radius - 0.5f;
                b.vy = -Math.abs(b.vy);
            }

            resolvePaddle(g, b);
            resolveBricks(g, b);

            if (b.y - b.radius > g.screenH) b.active = false;
        }
        g.ballCount = activeBalls(g);

        for (Ball b : g.balls)
            if (b.active && !b.stuck) normalizeSpeed(b, speed);

        // 全部球掉落
        if (g.ballCount == 0 && g.state == State.PLAY) {
            audio.play(Const.SFX_LOSE);
            if (--g.livesLeft > 0) {
                Ball b = g.balls[0];
                b.x = 0; b.y = 0; b.vx = 0; b.vy = 0;
                b.active = true; b.stuck = true; b.radius = g.ballRadius;
                b.x = g.paddleX + g.paddleWCur * 0.5f;
                b.y = g.paddleY - b.radius - 1;
                g.ballCount = 1;
                g.ballAlloc = 1;   // 重生后重置分配游标
                g.state = State.READY;
            } else {
                g.state = State.OVER;
            }
        }

        // 过关判定
        if (g.state == State.PLAY && g.levels[g.curLevel].brickCount <= 0) {
            g.state = State.CLEAR;
            g.clearTimer = 90;
            g.score += 1000;
            audio.play(Const.SFX_CLEAR);
        }

        if (g.state == State.PLAY) g.statTime += dt;
    }
}
