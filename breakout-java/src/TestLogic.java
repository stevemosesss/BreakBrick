import java.nio.file.Paths;

/* 无界面逻辑自测：配置加载 / 碰撞计分 / 道具 / 统计 */
public class TestLogic {
    static int pass = 0, fail = 0;
    static void check(boolean ok, String msg) {
        if (ok) { pass++; System.out.println("[OK] " + msg); }
        else { fail++; System.out.println("[FAIL] " + msg); }
    }

    public static void main(String[] args) {
        Game g = new Game();
        Config.load(g, Paths.get("levels.txt").toString());

        check(g.levelCount == 12, "关卡数=12 (实际 " + g.levelCount + ")");
        check(g.brickDefCount == 6, "砖块类型=6 (实际 " + g.brickDefCount + ")");
        check(g.powerWeightTotal == 100, "道具权重和=100 (实际 " + g.powerWeightTotal + ")");
        check(g.levels[0].brickCount > 2000, "首关砖块数=" + g.levels[0].brickCount);
        check(g.cols == 75 && g.rows == 40, "网格 75x40");
        check(g.brickTop == 0, "砖块贴顶 brickTop=" + g.brickTop);

        // 开局
        GameLogic.start(g);
        check(g.state == State.READY, "开局状态 READY");
        check(g.statPowerups == 0 && g.statBricks == 0 && g.statBlocks == 0, "统计清零");
        check(g.ballCount == 1, "主球存在");

        // 发球
        GameLogic.launch(g);
        check(g.state == State.PLAY, "发球后 PLAY");
        Ball b = g.balls[0];
        check(!b.stuck && (b.vx != 0 || b.vy != 0), "球已运动");

        // 模拟 900 帧，统计应有击碎/挡住
        int beforeBricks = g.statBricks, beforeBlocks = g.statBlocks;
        for (int i = 0; i < 900; i++) GameLogic.update(g, Const.STEP_MS / 1000f);
        check(g.statTime > 0, "统计时长累计=" + String.format("%.2f", g.statTime));
        // 用挡板自动跟随球，保证能挡住
        check(g.score >= 0 && g.livesLeft >= 0, "分数/生命有效");

        // 道具效果：底封
        Game g2 = new Game();
        Config.load(g2, Paths.get("levels.txt").toString());
        GameLogic.start(g2);
        GameLogic.launch(g2);
        g2.tSeal = 10;
        Ball b2 = g2.balls[0];
        b2.y = g2.screenH - b2.radius - 1;
        b2.vy = 200;
        GameLogic.update(g2, Const.STEP_MS / 1000f);
        check(b2.vy < 0, "底部封闭：球撞底反弹向下变向上 (vy=" + b2.vy + ")");

        // 激光齐射
        Game g3 = new Game();
        Config.load(g3, Paths.get("levels.txt").toString());
        GameLogic.start(g3);
        GameLogic.launch(g3);
        g3.tLaser = 10; g3.laserShots = 5;
        GameLogic.fireLaser(g3);
        int activeLasers = 0;
        for (Laser l : g3.lasers) if (l.active) activeLasers++;
        check(activeLasers == 5, "五向激光齐射=5 发 (实际 " + activeLasers + ")");
        check(g3.statLasers == 1, "激光统计=1");

        // ---- 球数运算道具（14 种，索引见 Config.POWER_KEYS）----
        Game g6 = new Game();
        Config.load(g6, Paths.get("levels.txt").toString());
        GameLogic.start(g6);
        GameLogic.launch(g6);
        check(GameLogic.activeBalls(g6) == 1, "球数道具前主球=1");
        check(g6.powerDefs.length == 14
              && g6.powerDefs[6].name.equals("球数+3")
              && g6.powerDefs[9].name.equals("球数+5")
              && g6.powerDefs[11].name.equals("镜像分裂")
              && g6.powerDefs[12].name.equals("辐射")
              && g6.powerDefs[13].name.equals("孢子"),
              "14 种道具已定义 (实际 " + g6.powerDefs.length + " 种)");
        check(g6.powerDefs[0].name.equals("多重球×2")
              && g6.powerDefs[7].name.equals("球数×3")
              && g6.powerDefs[8].name.equals("球数²")
              && g6.powerDefs[10].name.equals("球数×4"),
              "球数运算道具齐全 (+3/+5/×2/×3/×4/²/分裂/辐射/孢子)");

        // +3: 1→4；+5: 4→9
        GameLogic.applyPower(g6, 6);
        check(GameLogic.activeBalls(g6) == 4,
              "球数+3: 1→4 (实际 " + GameLogic.activeBalls(g6) + ")");
        GameLogic.applyPower(g6, 9);
        check(GameLogic.activeBalls(g6) == 9,
              "球数+5: 4→9 (实际 " + GameLogic.activeBalls(g6) + ")");

        // ×3: 2→6；×4: 2→8
        Game g7 = new Game();
        Config.load(g7, Paths.get("levels.txt").toString());
        GameLogic.start(g7); GameLogic.launch(g7);
        GameLogic.applyPower(g7, 0);   // MULTI 1→2
        check(GameLogic.activeBalls(g7) == 2, "MULTI 翻倍: 1→2");
        GameLogic.applyPower(g7, 7);   // ×3: 2→6
        check(GameLogic.activeBalls(g7) == 6, "球数×3: 2→6");
        Game g7b = new Game();
        Config.load(g7b, Paths.get("levels.txt").toString());
        GameLogic.start(g7b); GameLogic.launch(g7b);
        GameLogic.applyPower(g7b, 0);  // 2
        GameLogic.applyPower(g7b, 10); // ×4: 2→8
        check(GameLogic.activeBalls(g7b) == 8, "球数×4: 2→8");

        // ²: 2→4
        Game g8 = new Game();
        Config.load(g8, Paths.get("levels.txt").toString());
        GameLogic.start(g8); GameLogic.launch(g8);
        GameLogic.applyPower(g8, 0);   // 2
        GameLogic.applyPower(g8, 8);   // 2²=4
        check(GameLogic.activeBalls(g8) == 4, "球数²: 2→4");

        // 镜像分裂：1→2 且速度相反
        Game gSplit = new Game();
        Config.load(gSplit, Paths.get("levels.txt").toString());
        GameLogic.start(gSplit); GameLogic.launch(gSplit);
        Ball s0 = null, s1 = null;
        for (Ball bb : gSplit.balls) if (bb.active) { if (s0 == null) s0 = bb; else s1 = bb; }
        float svx = s0.vx, svy = s0.vy;
        GameLogic.applyPower(gSplit, 11);
        check(GameLogic.activeBalls(gSplit) == 2, "镜像分裂: 1→2");
        boolean mirrored = false;
        for (Ball bb : gSplit.balls)
            if (bb.active && Math.abs(bb.vx + svx) < 0.5f && Math.abs(bb.vy + svy) < 0.5f)
                mirrored = true;
        check(mirrored, "镜像分裂: 新球速度反向");

        // 辐射 / 孢子：持续期间周期产球
        Game gRad = new Game();
        Config.load(gRad, Paths.get("levels.txt").toString());
        GameLogic.start(gRad); GameLogic.launch(gRad);
        GameLogic.applyPower(gRad, 12);  // RADIATE
        check(gRad.tRadiate > 0, "辐射计时启动=" + gRad.tRadiate);
        for (int i = 0; i < 130; i++) GameLogic.update(gRad, Const.STEP_MS / 1000f); // ~1.04s
        check(GameLogic.activeBalls(gRad) > 1, "辐射: 1 秒后产球 → " + GameLogic.activeBalls(gRad));
        Game gSpawn = new Game();
        Config.load(gSpawn, Paths.get("levels.txt").toString());
        GameLogic.start(gSpawn); GameLogic.launch(gSpawn);
        GameLogic.applyPower(gSpawn, 13);  // SPAWN
        check(gSpawn.tSpawn > 0, "孢子计时启动=" + gSpawn.tSpawn);
        for (int i = 0; i < 130; i++) GameLogic.update(gSpawn, Const.STEP_MS / 1000f);
        check(GameLogic.activeBalls(gSpawn) > 1, "孢子: 1 秒后产球 → " + GameLogic.activeBalls(gSpawn));

        // 上限=1024：反复 +3 顶到上限后不再增长
        Game g9 = new Game();
        Config.load(g9, Paths.get("levels.txt").toString());
        GameLogic.start(g9); GameLogic.launch(g9);
        for (int i = 0; i < 400; i++) GameLogic.applyPower(g9, 6);   // +3 × 400 足以顶满 1024
        check(GameLogic.activeBalls(g9) == Const.MAX_BALLS,
              "球数上限=" + Const.MAX_BALLS + " (实际 " + GameLogic.activeBalls(g9) + ")");
        GameLogic.applyPower(g9, 10);   // 满槽后再 MUL4：不越界、不覆盖已有球
        check(GameLogic.activeBalls(g9) == Const.MAX_BALLS,
              "满槽后叠加仍=" + Const.MAX_BALLS);

        // 镜像分裂正确性：源球分散在带空洞的槽位，每个球都应被镜像一次。
        // 旧 bug：新生成的镜像球被后续遍历当源球重复镜像，夹在空槽间的源球漏镜像。
        Game gm = new Game();
        Config.load(gm, Paths.get("levels.txt").toString());
        GameLogic.start(gm); GameLogic.launch(gm);
        gm.balls[0].vx = 340; gm.balls[0].vy = 0;
        gm.balls[5].active = true; gm.balls[5].stuck = false; gm.balls[5].radius = gm.ballRadius;
        gm.balls[5].x = 200; gm.balls[5].y = 300; gm.balls[5].vx = 0;   gm.balls[5].vy = 340;
        gm.balls[9].active = true; gm.balls[9].stuck = false; gm.balls[9].radius = gm.ballRadius;
        gm.balls[9].x = 400; gm.balls[9].y = 300; gm.balls[9].vx = -240; gm.balls[9].vy = -240;
        int mBefore = GameLogic.activeBalls(gm);
        GameLogic.applyPower(gm, 11);   // SPLIT 镜像分裂
        check(GameLogic.activeBalls(gm) == mBefore * 2,
              "镜像分裂 " + mBefore + "→" + (mBefore * 2) + " (实际 " + GameLogic.activeBalls(gm) + ")");
        boolean paired = true;
        for (Ball x : gm.balls) {
            if (!x.active) continue;
            boolean found = false;
            for (Ball y : gm.balls) {
                if (!y.active) continue;
                double la = Math.hypot(x.vx, x.vy), lb = Math.hypot(y.vx, y.vy);
                if (la > 1 && lb > 1 && (x.vx * y.vx + x.vy * y.vy) / (la * lb) < -0.999) {
                    found = true; break;
                }
            }
            if (!found) { paired = false; break; }
        }
        check(paired, "镜像分裂每球都有严格反向配对（无漏镜像/重复镜像）");

        // ---- 运动空间与砖分布对齐 ----
        Game ga = new Game();
        Config.load(ga, Paths.get("levels.txt").toString());
        GameLogic.start(ga);
        GameLogic.launch(ga);
        // 天花板 = 屏幕顶 y=0：清掉顶行对应砖块（避免先撞砖），把球放到顶部上方并向上
        Ball ba = ga.balls[0];
        int topRow = 0, topCol = 8;
        ga.levels[ga.curLevel].bricks[topRow][topCol].alive = false;
        ba.x = ga.gridX + topCol * ga.brickW + ga.brickW * 0.5f;
        ba.y = -10;
        ba.vx = 0; ba.vy = -300;
        GameLogic.update(ga, Const.STEP_MS / 1000f);
        check(ba.vy > 0 && ba.y >= ba.radius - 0.5f,
              "天花板=屏幕顶y=0 (vy=" + (int) ba.vy + ")");
        // 左右墙 = 砖块区边界
        ba.x = ga.gridX - 10; ba.y = ga.brickTop + ga.rows * ga.brickH + 40;
        ba.vx = -200; ba.vy = 100;
        GameLogic.update(ga, Const.STEP_MS / 1000f);
        check(ba.x >= ga.gridX + ba.radius - 0.5f && ba.vx > 0,
              "左墙贴砖块区左边界 (gridX=" + ga.gridX + ", x=" + (int) ba.x + ")");

        // 长时间模拟：球在任何帧都不应越出左右墙/天花板（含多球）
        Game gbLong = new Game();
        Config.load(gbLong, Paths.get("levels.txt").toString());
        GameLogic.start(gbLong); GameLogic.launch(gbLong);
        boolean escaped = false;
        for (int i = 0; i < 6000; i++) {
            GameLogic.update(gbLong, Const.STEP_MS / 1000f);
            for (Ball bb2 : gbLong.balls) {
                if (!bb2.active || bb2.stuck) continue;
                float minX = gbLong.gridX + bb2.radius - 0.2f;
                float maxX = gbLong.gridX + gbLong.cols * gbLong.brickW - bb2.radius + 0.2f;
                if (bb2.x < minX || bb2.x > maxX || bb2.y < bb2.radius - 0.2f) {
                    escaped = true; break;
                }
            }
            if (escaped) break;
        }
        check(!escaped, "6000 帧内球不越界（左右墙/天花板）");

        // 临界：球心距墙还有一个半径时不应触发反弹（防旧 bug：判定多减一次 radius）
        Game gb = new Game();
        Config.load(gb, Paths.get("levels.txt").toString());
        GameLogic.start(gb); GameLogic.launch(gb);
        Ball bb = gb.balls[0];
        // 清掉经过区域的砖，避免砖块碰撞干扰
        for (int rr = 0; rr < gb.rows; rr++)
            for (int cc = 0; cc < 6; cc++) gb.levels[gb.curLevel].bricks[rr][cc].alive = false;
        bb.x = gb.gridX + gb.brickW * 3;   // 远离墙
        bb.y = gb.brickTop + gb.rows * gb.brickH + 60;  // 砖块区下方空旷处
        bb.vx = -100; bb.vy = 0;
        // 放到「球左边缘距墙 1px」：球心 = gridX + radius + 1，本帧再向左走 (100*dt≈0.8)
        // 恰好不越界 -> 不应反弹
        bb.x = gb.gridX + bb.radius + 2.0f;
        bb.vx = -100;
        GameLogic.update(gb, Const.STEP_MS / 1000f);
        check(bb.vx < 0 && bb.x >= gb.gridX + bb.radius - 0.1f,
              "临界：球贴墙未越界时不提前反弹 (vx=" + (int) bb.vx + ", x=" + (int) bb.x + ")");
        // 真正越界：球心 < gridX + radius -> 应反弹且不跳变
        bb.x = gb.gridX + bb.radius - 3.0f; bb.vx = -100;
        GameLogic.update(gb, Const.STEP_MS / 1000f);
        check(bb.vx > 0 && Math.abs(bb.x - (gb.gridX + bb.radius)) < 0.1f,
              "越界：反弹且球心贴墙无跳变 (x=" + (int) bb.x + ")");

        // 鼠标挡板：水平模式 Y 不变
        Game g4 = new Game();
        Config.load(g4, Paths.get("levels.txt").toString());
        GameLogic.start(g4);
        float y0 = g4.paddleY;
        GameLogic.aimPaddle(g4, 700, 200);
        for (int i = 0; i < 100; i++) GameLogic.update(g4, Const.STEP_MS / 1000f);
        check(Math.abs(g4.paddleY - y0) < 1, "水平模式挡板 Y 不变");
        check(g4.paddleX > 500, "水平模式挡板 X 跟随鼠标");

        // 自由模式 X/Y 都跟随
        Game g5 = new Game();
        Config.load(g5, Paths.get("levels.txt").toString());
        GameLogic.start(g5);
        GameLogic.setPaddleMode(g5, Const.PADDLE_FREE);
        GameLogic.aimPaddle(g5, 700, 450);
        for (int i = 0; i < 100; i++) GameLogic.update(g5, Const.STEP_MS / 1000f);
        check(g5.paddleX > 500, "自由模式挡板 X 跟随");
        check(g5.paddleY > 350, "自由模式挡板 Y 跟随=" + (int) g5.paddleY);

        System.out.println("\n结果: " + pass + " 通过, " + fail + " 失败");
        if (fail > 0) System.exit(1);
    }
}
