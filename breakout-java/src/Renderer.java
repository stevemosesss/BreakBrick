import java.awt.*;
import java.awt.image.BufferedImage;

/* ============================================================
 * Renderer.java —— Swing 双缓冲渲染（对应 C 版 render.c）
 * 逻辑画面固定 900×640，等比缩放居中；菜单/编辑器/游戏/HUD/结算。
 * ============================================================ */
final class Renderer {
    /* 编辑器专用格子：40 行需压缩高度才能完整显示（44px 起，约 11px/行） */
    private static final int ED_CELL_H = 11;
    private static final int ED_GY = 44;

    private final Game g;
    private final Font fontUI, fontBig, fontTitle, fontSmall;

    Renderer(Game g) {
        this.g = g;
        fontUI = new Font("Microsoft YaHei", Font.PLAIN, 14);
        fontBig = new Font("Microsoft YaHei", Font.BOLD, 22);
        fontTitle = new Font("Microsoft YaHei", Font.BOLD, 46);
        fontSmall = new Font("Microsoft YaHei", Font.PLAIN, 11);
    }

    /* 主绘制：把逻辑画面画到 BufferedImage，再等比缩放贴到面板 */
    void draw(Graphics2D panel, int cw, int ch, double scale, int offx, int offy) {
        BufferedImage img = new BufferedImage(g.screenW, g.screenH, BufferedImage.TYPE_INT_RGB);
        Graphics2D dc = img.createGraphics();
        dc.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_OFF);
        dc.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);

        drawBackground(dc);
        if (g.state == State.MENU) {
            drawMenu(dc);
        } else if (g.state == State.EDITOR) {
            drawEditor(dc);
        } else {
            drawGame(dc);
        }

        dc.dispose();
        // 黑边
        panel.setColor(new Color(0x0E1117));
        panel.fillRect(0, 0, cw, ch);
        panel.drawImage(img, offx, offy, (int) (g.screenW * scale), (int) (g.screenH * scale), null);
    }

    private void drawBackground(Graphics2D dc) {
        dc.setColor(Game.awtColor(0x1B2A4A));
        dc.fillRect(0, 0, g.screenW, g.screenH);
    }

    /* ---------- 首页 ---------- */
    private static final String[] MENU_ITEMS = {"开始游戏", "关卡自定义", "退出"};
    private final Rectangle[] menuRects = new Rectangle[MENU_ITEMS.length];

    private void drawMenu(Graphics2D dc) {
        dc.setFont(fontTitle);
        drawText(dc, g.screenW / 2, 150, "像素打砖块 · 流畅音效版", new Color(0x00E5FF), true);
        dc.setFont(fontUI);
        drawText(dc, g.screenW / 2, 190,
                 g.levelCount + " 关 · " + Const.PWR_COUNT + " 种道具 · 程序化音效（默认开启）· 当局统计",
                 new Color(0x9AB4D8), true);

        int baseY = g.screenH / 2 - 60;
        for (int i = 0; i < MENU_ITEMS.length; i++) {
            int y = baseY + i * 50;
            Rectangle r = new Rectangle(g.screenW / 2 - 130, y - 24, 260, 42);
            menuRects[i] = r;
            boolean sel = i == g.menuSel;
            dc.setColor(sel ? new Color(0x00E5FF) : new Color(0x2A3A56));
            dc.fillRect(r.x, r.y, r.width, r.height);
            dc.setFont(fontBig);
            drawTextIn(dc, r, MENU_ITEMS[i], sel ? new Color(0x0E1117) : new Color(0xE6ECF5), true);
        }

        // 道具说明表：从配置动态读取，两列显示（字母 + 名称 + 效果）
        drawPowerupGuide(dc);

        dc.setFont(fontUI);
        drawText(dc, g.screenW / 2, g.screenH - 24,
                 "↑↓ 选择 / 鼠标点击   Enter 确认    ·    游戏中 M 切换鼠标水平/上下",
                 new Color(0x7C91B9), true);
    }

    /* 首页道具说明：两列，动态读取 powerDefs，带道具色块与字母 */
    private void drawPowerupGuide(Graphics2D dc) {
        int total = Const.PWR_COUNT;
        int colCount = (total + 1) / 2;                 // 两列
        int startY = 410;
        int lineH = 20;
        int leftX = g.screenW / 2 - 290;
        int rightX = g.screenW / 2 + 30;

        dc.setFont(fontSmall);
        drawText(dc, g.screenW / 2, startY - 12,
                 "── 道具说明（字母 = 掉落块标识）──", new Color(0x5F7BA8), true);
        for (int i = 0; i < total; i++) {
            PowerDef pd = g.powerDefs[i];
            if (pd == null) continue;
            int col = i / colCount;
            int row = i % colCount;
            int x = col == 0 ? leftX : rightX;
            int y = startY + row * lineH;

            // 色块 + 字母
            dc.setColor(Game.awtColor(pd.color));
            dc.fillRect(x, y - 11, 16, 15);
            dc.setColor(new Color(0x0E1117));
            drawText(dc, x + 8, y + 1, String.valueOf(pd.letter), new Color(0x0E1117), true);
            // 名称 + 权重
            drawText(dc, x + 24, y + 1, pd.name + "  (权重" + pd.weight + ")",
                     new Color(0xB9CBE4), false);
        }
    }

    Rectangle menuItemAt(int lx, int ly) {
        for (Rectangle r : menuRects)
            if (r != null && r.contains(lx, ly)) return r;
        return null;
    }
    int menuIndexAt(int lx, int ly) {
        for (int i = 0; i < menuRects.length; i++)
            if (menuRects[i] != null && menuRects[i].contains(lx, ly)) return i;
        return -1;
    }

    /* ---------- 编辑器 ---------- */
    private void drawEditor(Graphics2D dc) {
        Level lv = g.levels[g.edLevel];
        dc.setFont(fontBig);
        drawText(dc, g.screenW / 2, 32,
                 "关卡编辑器  关卡 " + (g.edLevel + 1) + "/" + g.levelCount,
                 new Color(0x00E5FF), true);

        // 网格（放大格子，纵向填满屏幕）
        int cw = g.brickW, ch = ED_CELL_H;
        int gw = lv.cols * cw, gh = lv.rows * ch;
        int gx = (g.screenW - gw) / 2, gy = ED_GY;
        dc.setColor(new Color(0x142037));
        dc.fillRect(gx - 4, gy - 4, gw + 8, gh + 8);
        for (int r = 0; r < lv.rows; r++) {
            for (int c = 0; c < lv.cols; c++) {
                int di = lv.bricks[r][c].def;
                int x = gx + c * cw, y = gy + r * ch;
                if (di >= 0 && di < g.brickDefCount) {
                    dc.setColor(Game.awtColor(g.brickDefs[di].color));
                    dc.fillRect(x, y, cw, ch);
                } else {
                    dc.setColor(new Color(0x0E1626));
                    dc.fillRect(x, y, cw, ch);
                }
            }
        }
        // 光标
        int cx = gx + g.edCol * cw, cy = gy + g.edRow * ch;
        dc.setColor(Color.WHITE);
        dc.setStroke(new BasicStroke(1.5f));
        dc.drawRect(cx - 1, cy - 1, cw + 2, ch + 2);

        // 调色板
        dc.setFont(fontUI);
        int px = 20, py = gy + gh + 30;
        drawText(dc, px, py, "笔刷(1-4,0擦):", new Color(0xC8D4E8), false);
        px += 120;
        for (int i = 0; i < g.brickDefCount; i++) {
            dc.setColor(Game.awtColor(g.brickDefs[i].color));
            dc.fillRect(px, py - 12, 20, 20);
            dc.setColor(g.edBrush == i + 1 ? Color.WHITE : new Color(0x8090A8));
            dc.drawRect(px, py - 12, 20, 20);
            px += 26;
        }

        drawText(dc, g.screenW / 2, g.screenH - 40,
                 g.edMsg + "   [" + "[" + "]" + "] 切关",
                 new Color(0x90C8FF), true);
    }

    /* 编辑器网格命中：客户区逻辑坐标 → 行列（与放大后的格子一致） */
    int[] editorCellAt(int lx, int ly) {
        Level lv = g.levels[g.edLevel];
        int gw = lv.cols * g.brickW;
        int gx = (g.screenW - gw) / 2;
        int col = (lx - gx) / g.brickW;
        int row = (ly - ED_GY) / ED_CELL_H;
        if (row < 0 || row >= lv.rows || col < 0 || col >= lv.cols) return null;
        return new int[]{row, col};
    }

    /* ---------- 游戏 ---------- */
    private void drawGame(Graphics2D dc) {
        // 游戏区
        dc.setColor(new Color(0x142037));
        dc.fillRect(g.gridX - 6, g.brickTop - 6,
                    g.screenW - (g.gridX - 6), g.screenH - 6);

        // 砖块（纯色满格）
        Level lv = g.levels[g.curLevel];
        for (int r = 0; r < lv.rows; r++) {
            for (int c = 0; c < lv.cols; c++) {
                Brick bk = lv.bricks[r][c];
                if (!bk.alive) continue;
                dc.setColor(Game.awtColor(bk.color));
                dc.fillRect(g.gridX + c * g.brickW, g.brickTop + r * g.brickH,
                            g.brickW, g.brickH);
            }
        }

        // 底部封闭线
        if (g.tSeal > 0) {
            boolean blink = g.tSeal < 3 && ((int) (g.tSeal * 6) % 2 == 0);
            if (!blink) {
                dc.setColor(new Color(0x18FFFF));
                dc.fillRect(g.gridX - 6, g.screenH - 12,
                            g.screenW - (g.gridX - 6), 6);
            }
        }

        // 道具
        dc.setFont(fontUI);
        for (PowerUp pu : g.powerups) {
            if (!pu.active) continue;
            dc.setColor(Game.awtColor(g.powerDefs[pu.type].color));
            dc.fillRect((int) pu.x - 9, (int) pu.y - 9, 18, 18);
            dc.setColor(new Color(0x0A0C10));
            String letter = String.valueOf(g.powerDefs[pu.type].letter);
            drawText(dc, pu.x, pu.y - 6, letter, new Color(0x0A0C10), true);
        }

        // 激光
        if (g.tLaser > 0) {
            dc.setColor(new Color(0xF5F8FF));
            for (Laser l : g.lasers) {
                if (!l.active) continue;
                dc.fillRect((int) l.x - 1, (int) l.y - 12, 2, 12);
            }
        }

        // 挡板
        dc.setColor(g.tExpand > 0 ? new Color(0xFFDC5A) : new Color(0x00E5FF));
        dc.fillRect((int) g.paddleX, (int) g.paddleY, (int) g.paddleWCur, (int) g.paddleH);

        // 枪口图标
        if (g.tLaser > 0) {
            int cx = (int) (g.paddleX + g.paddleWCur * 0.5f);
            int py = (int) g.paddleY;
            dc.setColor(new Color(0xF5F8FF));
            dc.fillRect(cx - 4, py - 8, 8, 10);
            dc.fillRect(cx - 7, py - 5, 3, 5);
            dc.fillRect(cx + 4, py - 5, 3, 5);
            dc.setColor(new Color(0x18FFFF));
            dc.fillRect(cx - 2, py - 10, 4, 3);
        }

        // 球
        dc.setColor(new Color(0xF5F8FF));
        for (Ball b : g.balls) {
            if (!b.active) continue;
            int r = (int) b.radius;
            dc.fillOval((int) b.x - r, (int) b.y - r, r * 2, r * 2);
        }

        // 粒子
        for (Particle p : g.particles) {
            if (!p.active) continue;
            dc.setColor(Game.awtColor(p.color));
            dc.fillRect((int) p.x, (int) p.y, p.size, p.size);
        }

        drawHud(dc);
        if (g.state != State.PLAY) drawOverlay(dc);
    }

    private void drawHud(Graphics2D dc) {
        /* 砖块贴顶铺满：HUD 叠在砖块上方，加半透明深色底条保证可读 */
        java.awt.Composite old = dc.getComposite();
        dc.setComposite(java.awt.AlphaComposite.getInstance(
                java.awt.AlphaComposite.SRC_OVER, 0.55f));
        dc.setColor(new Color(0x0A0E18));
        dc.fillRect(0, 0, g.screenW, 52);
        dc.setComposite(old);

        dc.setFont(fontUI);
        int y1 = 18, y2 = 37;
        drawText(dc, 16, y1, "分数 " + g.score, new Color(0xE6ECF5), false);
        drawText(dc, 140, y1, "生命 " + g.livesLeft, new Color(0xFF6E6E), false);
        drawText(dc, 258, y1, "关卡 " + (g.curLevel + 1) + "/" + g.levelCount,
                 new Color(0xE6ECF5), false);

        // 第一行右侧：道具状态
        int bx = 430;
        if (g.tExpand > 0) {
            drawText(dc, bx, y1, "加宽 " + (int) g.tExpand + "s", new Color(0x00E853), false);
            bx += 90;
        }
        if (g.tLaser > 0) {
            drawText(dc, bx, y1, "激光 x" + g.laserShots + " [空格]", new Color(0xFF5AA0), false);
            bx += 130;
        }
        if (g.tSeal > 0) {
            drawText(dc, bx, y1, "底封 " + (int) g.tSeal + "s", new Color(0x18FFFF), false);
        }
        drawText(dc, g.screenW - 92, y1, "掉落 " + g.dropRate + "%",
                 new Color(0xB4BECD), false);

        // 第二行左侧：当局统计
        int mm = (int) g.statTime / 60, ss = (int) g.statTime % 60;
        drawText(dc, 16, y2,
                 "当局  道具 x" + g.statPowerups + "  挡住 x" + g.statBlocks +
                 "  击碎 x" + g.statBricks + "  激光 x" + g.statLasers +
                 "  时长 " + String.format("%02d:%02d", mm, ss),
                 new Color(0x8CE6C8), false);

        // 第二行右侧：模式提示
        if (g.paddleMode == Const.PADDLE_FREE)
            drawText(dc, g.screenW - 250, y2, "鼠标 XY 自由  Y=" + (int) g.paddleY + " [M 切换]",
                     new Color(0xFFC85A), false);
        else
            drawText(dc, g.screenW - 250, y2, "鼠标水平  [M 切自由]",
                     new Color(0x96C8FF), false);
    }

    private void drawOverlay(Graphics2D dc) {
        if (g.state == State.READY) {
            drawDim(dc);
            dc.setFont(fontBig);
            String tip = g.paddleMode == Const.PADDLE_FREE
                ? "按 空格 发球   鼠标移动挡板（可上下）"
                : "按 空格 发球   鼠标左右移动挡板";
            drawText(dc, g.screenW / 2, g.screenH / 2 - 20, tip, new Color(0xF0F5FF), true);
        } else if (g.state == State.PAUSE) {
            drawDim(dc);
            dc.setFont(fontBig);
            drawText(dc, g.screenW / 2, g.screenH / 2, "已暂停 [P 继续]", new Color(0xF0F5FF), true);
        } else if (g.state == State.OVER || g.state == State.WIN) {
            drawDim(dc);
            dc.setColor(new Color(0x1B2A4A));
            dc.fillRect(g.screenW / 2 - 260, g.screenH / 2 - 88, 520, 176);
            dc.setColor(new Color(0x3A5178));
            dc.drawRect(g.screenW / 2 - 260, g.screenH / 2 - 88, 520, 176);
            dc.setFont(fontBig);
            drawText(dc, g.screenW / 2, g.screenH / 2 - 58,
                     g.state == State.WIN ? "全部通关！" : "游戏结束",
                     g.state == State.WIN ? new Color(0xFFDC5A) : new Color(0xFF6E6E), true);
            dc.setFont(fontUI);
            drawText(dc, g.screenW / 2, g.screenH / 2 - 12,
                     "最终得分 " + g.score, new Color(0xE6ECF5), true);
            drawText(dc, g.screenW / 2, g.screenH / 2 + 12,
                     "道具 x" + g.statPowerups + "   挡住 x" + g.statBlocks +
                     "   击碎 x" + g.statBricks + "   激光 x" + g.statLasers,
                     new Color(0x8CE6C8), true);
            drawText(dc, g.screenW / 2, g.screenH / 2 + 36,
                     "[R 重开   Esc 首页]", new Color(0xB4BECD), true);
        }
    }

    private void drawDim(Graphics2D dc) {
        dc.setColor(new Color(0, 0, 0, 120));
        dc.fillRect(0, 0, g.screenW, g.screenH);
    }

    /* 文本绘制：center=true 水平居中 */
    private void drawText(Graphics2D dc, float x, float y, String s, Color c, boolean center) {
        dc.setColor(c);
        if (center) {
            int w = dc.getFontMetrics().stringWidth(s);
            dc.drawString(s, x - w / 2f, y);
        } else {
            dc.drawString(s, x, y);
        }
    }

    private void drawTextIn(Graphics2D dc, Rectangle r, String s, Color c, boolean center) {
        drawText(dc, r.x + r.width / 2f, r.y + r.height / 2f + 6, s, c, center);
    }
}
