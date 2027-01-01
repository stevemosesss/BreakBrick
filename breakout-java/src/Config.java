import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

/* ============================================================
 * Config.java —— levels.txt 数据驱动配置解析与保存
 * 逐行状态机，容错跳过未知行；文件定义覆盖内置默认。
 * ============================================================ */
final class Config {
    private Config() {}

    private static final String[] POWER_KEYS = {
        "MULTI", "LASER", "LASER3", "LASER5", "LIFE", "SEAL", "PLUS3",
        "MUL3", "SQ2", "PLUS5", "MUL4", "SPLIT", "RADIATE", "SPAWN"
    };

    static int hexColor(String s) {
        if (s == null || s.length() < 6) return 0;
        try {
            int r = Integer.parseInt(s.substring(0, 2), 16);
            int g = Integer.parseInt(s.substring(2, 4), 16);
            int b = Integer.parseInt(s.substring(4, 6), 16);
            return (r << 16) | (g << 8) | b;
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    private static int powerIndex(String s) {
        for (int i = 0; i < Const.PWR_COUNT; i++)
            if (POWER_KEYS[i].equalsIgnoreCase(s)) return i;
        return -1;
    }

    private static int findBrickDef(Game g, char ch) {
        for (int i = 0; i < g.brickDefCount; i++)
            if (g.brickDefs[i].ch == ch) return i;
        return -1;
    }

    static void defaults(Game g) {
        g.brickDefs[0] = new BrickDef('1', "黄砖", 1, 10, 0xFFD600, 0);
        g.brickDefs[1] = new BrickDef('2', "绿砖", 1, 15, 0x21E621, 0);
        g.brickDefs[2] = new BrickDef('3', "钢砖", 2, 30, 0x6B6B8C, 0);
        g.brickDefs[3] = new BrickDef('4', "奖励砖", 1, 20, 0xFF8C00, 25);
        g.brickDefCount = 4;

        g.powerDefs[0]  = new PowerDef("多重球×2",  10, 0f, 0x00B8D4, 'M');
        g.powerDefs[1]  = new PowerDef("单发激光",   8, 14f, 0xF50057, 'L');
        g.powerDefs[2]  = new PowerDef("三向激光",   6, 14f, 0xFF4081, '3');
        g.powerDefs[3]  = new PowerDef("五向激光",   4, 14f, 0xE040FB, '5');
        g.powerDefs[4]  = new PowerDef("额外生命",   6, 0f, 0xFF5252, '+');
        g.powerDefs[5]  = new PowerDef("底部封闭",  10, 12f, 0x18FFFF, 'B');
        g.powerDefs[6]  = new PowerDef("球数+3",     8, 0f, 0x00E5FF, 'A');
        g.powerDefs[7]  = new PowerDef("球数×3",     6, 0f, 0xFF6D00, 'T');
        g.powerDefs[8]  = new PowerDef("球数²",      4, 0f, 0xE1EEF1, '2');
        g.powerDefs[9]  = new PowerDef("球数+5",     7, 0f, 0x69F0AE, 'F');
        g.powerDefs[10] = new PowerDef("球数×4",     5, 0f, 0xFF9E40, 'Q');
        g.powerDefs[11] = new PowerDef("镜像分裂",   8, 0f, 0x40C4FF, 'S');
        g.powerDefs[12] = new PowerDef("辐射",       8, 10f, 0xFFD740, 'R');
        g.powerDefs[13] = new PowerDef("孢子",      10, 8f, 0xB388FF, 'P');
        // 10+8+6+4+6+10+8+6+4+7+5+8+8+10 = 100
        g.powerWeightTotal = 100;

        g.screenW = 900; g.screenH = 640;
        g.cols = 75; g.rows = 40;
        g.brickW = 12; g.brickH = 10; g.brickTop = 0;
        g.paddleW = 90; g.paddleH = 10; g.paddleSpeed = 620f;
        g.ballRadius = 4; g.ballSpeed = 340f;
        g.lives = 3; g.dropRate = 16;
        g.paddleMode = Const.PADDLE_HORIZONTAL;
        g.levelCount = 0;

        // 内置兜底关卡（5 行 × 70 列）
        String[] rows = {
            "11111111111111111111111111111111111111111111111111111111111111111111",
            "12222222222222222222222222222222222222222222222222222222222222222221",
            "12333333333333333333333333333333333333333333333333333333333333333321",
            "12222222222222222222222222222222222222222222222222222222222222222221",
            "11111111111111111111111111111111111111111111111111111111111111111111"
        };
        Level lv = g.levels[0];
        lv.name = "内置关卡";
        g.cols = 70; g.rows = 5;
        for (int r = 0; r < rows.length; r++) {
            int len = rows[r].length();
            for (int c = 0; c < len; c++) {
                int di = findBrickDef(g, rows[r].charAt(c));
                if (di < 0) continue;
                setBrick(g, lv, r, c, di);
            }
            if (len > lv.cols) lv.cols = len;
        }
        lv.rows = rows.length;
        g.levelCount = 1;
    }

    private static void setBrick(Game g, Level lv, int r, int c, int di) {
        Brick bk = lv.bricks[r][c];
        BrickDef d = g.brickDefs[di];
        bk.def = di; bk.hp = d.hp; bk.score = d.score;
        bk.color = d.color; bk.dropBonus = d.dropBonus; bk.alive = true;
        lv.brickCount++;
    }

    static void load(Game g, String path) {
        defaults(g);
        Path p = Paths.get(path);
        if (!Files.exists(p)) return;   // 用内置关卡

        List<String> lines;
        try {
            lines = Files.readAllLines(p, StandardCharsets.UTF_8);
        } catch (IOException e) {
            return;
        }

        // 文件存在：清空内置关卡准备读入（连同砖块计数一起清，避免累加）
        for (Level lv : g.levels) {
            lv.brickCount = 0;
            lv.rows = 0;
            lv.cols = 0;
            for (int r = 0; r < Const.MAX_ROWS; r++)
                for (int c = 0; c < Const.MAX_COLS; c++) {
                    lv.bricks[r][c].def = -1;
                    lv.bricks[r][c].alive = false;
                }
        }
        g.levelCount = 0;

        int levelOpen = -1, row = 0;
        boolean brickFromFile = false;

        for (String raw : lines) {
            String line = raw.trim();
            if (line.isEmpty() || line.startsWith("#") || line.startsWith(";")) continue;

            if (levelOpen >= 0) {
                Level lv = g.levels[levelOpen];
                if (line.equalsIgnoreCase("END")) {
                    lv.rows = row;
                    levelOpen = -1;
                    continue;
                }
                if (row >= Const.MAX_ROWS) continue;
                for (int c = 0; c < Const.MAX_COLS && c < line.length(); c++) {
                    char ch = line.charAt(c);
                    if (ch == '.' || ch == ' ') continue;
                    int di = findBrickDef(g, ch);
                    if (di < 0) continue;
                    if (c >= lv.cols) lv.cols = c + 1;
                    setBrick(g, lv, row, c, di);
                }
                row++;
                continue;
            }

            String[] parts = line.split("\\s+", 2);
            String kw = parts[0];
            String arg = parts.length > 1 ? parts[1].trim() : "";

            if (kw.equalsIgnoreCase("SCREEN")) {
                int[] v = ints(arg, 2);
                if (v != null) { g.screenW = v[0]; g.screenH = v[1]; }
            } else if (kw.equalsIgnoreCase("GRID")) {
                int[] v = ints(arg, 5);
                if (v != null) {
                    g.cols = v[0]; g.rows = v[1];
                    g.brickW = v[2]; g.brickH = v[3]; g.brickTop = v[4];
                }
            } else if (kw.equalsIgnoreCase("PADDLE")) {
                float[] v = floats(arg, 3);
                if (v != null) { g.paddleW = v[0]; g.paddleH = v[1]; g.paddleSpeed = v[2]; }
            } else if (kw.equalsIgnoreCase("BALL")) {
                float[] v = floats(arg, 2);
                if (v != null) { g.ballRadius = v[0]; g.ballSpeed = v[1]; }
            } else if (kw.equalsIgnoreCase("LIVES")) {
                int[] v = ints(arg, 1); if (v != null) g.lives = v[0];
            } else if (kw.equalsIgnoreCase("DROP")) {
                int[] v = ints(arg, 1);
                if (v != null) { g.dropRate = Math.max(0, Math.min(100, v[0])); }
            } else if (kw.equalsIgnoreCase("BRICK")) {
                String[] t = arg.split("\\s+");
                if (t.length >= 6) {
                    if (!brickFromFile) { g.brickDefCount = 0; brickFromFile = true; }
                    if (g.brickDefCount < Const.MAX_BRICK_DEFS) {
                        g.brickDefs[g.brickDefCount++] = new BrickDef(
                            t[0].charAt(0), t[1], parseInt(t[2]), parseInt(t[3]),
                            hexColor(t[4]), parseInt(t[5]));
                    }
                }
            } else if (kw.equalsIgnoreCase("POWER")) {
                String[] t = arg.split("\\s+");
                if (t.length >= 6) {
                    int pi = powerIndex(t[0]);
                    if (pi >= 0) {
                        g.powerDefs[pi] = new PowerDef(t[1], Math.max(0, parseInt(t[2])),
                            parseInt(t[3]), hexColor(t[4]), t[5].charAt(0));
                    }
                }
            } else if (kw.equalsIgnoreCase("LEVEL")) {
                if (g.levelCount < Const.MAX_LEVELS) {
                    g.levels[g.levelCount].name = arg;
                    levelOpen = g.levelCount++;
                    row = 0;
                }
            }
        }

        g.powerWeightTotal = 0;
        for (int i = 0; i < Const.PWR_COUNT; i++)
            g.powerWeightTotal += g.powerDefs[i].weight;

        if (g.levelCount == 0) GameLogic.loadLevel(g, 0);
    }

    /* 保存：替换所有 LEVEL 段，其余原样保留 */
    static boolean save(Game g, String path) {
        Path p = Paths.get(path);
        if (!Files.exists(p)) return false;
        List<String> out = new ArrayList<>();
        boolean inLevel = false, written = false;
        try {
            for (String line : Files.readAllLines(p, StandardCharsets.UTF_8)) {
                String t = line.trim();
                if (!inLevel && t.toUpperCase().startsWith("LEVEL")) {
                    if (!written) {
                        for (int li = 0; li < g.levelCount; li++) {
                            Level lv = g.levels[li];
                            out.add("");
                            out.add("LEVEL " + (lv.name.isEmpty() ? "未命名关卡" : lv.name));
                            for (int r = 0; r < lv.rows; r++) {
                                StringBuilder sb = new StringBuilder();
                                for (int c = 0; c < lv.cols; c++) {
                                    int di = lv.bricks[r][c].def;
                                    sb.append(di >= 0 && di < g.brickDefCount
                                        ? g.brickDefs[di].ch : '.');
                                }
                                out.add(sb.toString());
                            }
                            out.add("END");
                        }
                        written = true;
                    }
                    inLevel = true;
                    continue;
                }
                if (!inLevel) out.add(line);
            }
            if (!written) return false;
            Files.write(p, out, StandardCharsets.UTF_8);
            return true;
        } catch (IOException e) {
            return false;
        }
    }

    private static int parseInt(String s) {
        try { return Integer.parseInt(s); } catch (Exception e) { return 0; }
    }
    private static int[] ints(String s, int n) {
        String[] t = s.split("\\s+");
        if (t.length < n) return null;
        int[] v = new int[n];
        for (int i = 0; i < n; i++) v[i] = parseInt(t[i]);
        return v;
    }
    private static float[] floats(String s, int n) {
        String[] t = s.split("\\s+");
        if (t.length < n) return null;
        float[] v = new float[n];
        for (int i = 0; i < n; i++) {
            try { v[i] = Float.parseFloat(t[i]); } catch (Exception e) { v[i] = 0; }
        }
        return v;
    }
}
