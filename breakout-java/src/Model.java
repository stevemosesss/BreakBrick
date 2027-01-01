import java.awt.Color;

/* ============================================================
 * Model.java —— 全部数据结构与常量（对应 C 版 breakout.h）
 * 逻辑固定步长 125Hz；所有颜色用 0x00RRGGBB 整数表示。
 * ============================================================ */

final class Const {
    static final int MAX_LEVELS = 12;
    static final int MAX_ROWS = 40;
    static final int MAX_COLS = 80;
    static final int MAX_BALLS = 1024;
    static final int MAX_POWERUPS = 64;
    static final int MAX_PARTICLES = 256;
    static final int MAX_LASERS = 32;
    static final int MAX_BRICK_DEFS = 16;
    static final int PWR_COUNT = 14;

    static final float STEP_MS = 8f;                 // 125Hz
    static final float PADDLE_FOLLOW_SPEED = 2600f;  // px/s

    static final int PADDLE_HORIZONTAL = 0;
    static final int PADDLE_FREE = 1;

    // 音效 ID
    static final int SFX_BRICK = 0, SFX_BRICK2 = 1, SFX_BRICK3 = 2;
    static final int SFX_PADDLE = 3, SFX_LASER = 4, SFX_POWERUP = 5;
    static final int SFX_WALL = 6, SFX_LOSE = 7, SFX_CLEAR = 8, SFX_COUNT = 9;

    private Const() {}
}

enum State {
    MENU, EDITOR, READY, PLAY, PAUSE, CLEAR, OVER, WIN
}

/* 砖块类型定义 */
final class BrickDef {
    char ch;
    String name;
    int hp, score;
    int color;       // 0x00RRGGBB
    int dropBonus;   // 掉落加成百分点
    BrickDef(char ch, String name, int hp, int score, int color, int dropBonus) {
        this.ch = ch; this.name = name; this.hp = hp; this.score = score;
        this.color = color; this.dropBonus = dropBonus;
    }
}

/* 道具定义 */
final class PowerDef {
    String name;
    int weight;
    float duration;
    int color;
    char letter;
    PowerDef(String name, int weight, float duration, int color, char letter) {
        this.name = name; this.weight = weight; this.duration = duration;
        this.color = color; this.letter = letter;
    }
}

/* 砖块实例 */
final class Brick {
    int hp, score;
    int def = -1;    // BrickDef 下标，-1 空
    int color;
    int dropBonus;
    boolean alive;
}

/* 关卡 */
final class Level {
    String name = "";
    int rows, cols;
    Brick[][] bricks = new Brick[Const.MAX_ROWS][Const.MAX_COLS];
    int brickCount;
    Level() {
        for (int r = 0; r < Const.MAX_ROWS; r++)
            for (int c = 0; c < Const.MAX_COLS; c++)
                bricks[r][c] = new Brick();
    }
}

final class Ball {
    float x, y, vx, vy, radius;
    boolean active, stuck;
}

final class PowerUp {
    float x, y, vy;
    int type;
    boolean active;
}

final class Particle {
    float x, y, vx, vy, life;
    int color, size;
    boolean active;
}

final class Laser {
    float x, y, vx, vy;
    boolean active;
}

/* 游戏全部状态 */
final class Game {
    // ---- 配置 ----
    int screenW = 900, screenH = 640;
    int cols = 70, rows = 24;
    int brickW = 12, brickH = 10, brickTop = 84;
    int gridX;
    float paddleW = 90, paddleH = 10, paddleSpeed = 620f;
    float ballRadius = 4, ballSpeed = 340f;
    int lives = 3;
    int dropRate = 16;

    BrickDef[] brickDefs = new BrickDef[Const.MAX_BRICK_DEFS];
    int brickDefCount;
    PowerDef[] powerDefs = new PowerDef[Const.PWR_COUNT];
    int powerWeightTotal;

    Level[] levels = new Level[Const.MAX_LEVELS];
    int levelCount, curLevel;

    // ---- 运行时 ----
    State state = State.MENU;
    int score, livesLeft;
    float paddleX, paddleY;
    float paddleTargetX, paddleTargetY;
    float paddleWCur;
    int paddleMode = Const.PADDLE_HORIZONTAL;
    int combo;

    Ball[] balls = new Ball[Const.MAX_BALLS];
    PowerUp[] powerups = new PowerUp[Const.MAX_POWERUPS];
    Particle[] particles = new Particle[Const.MAX_PARTICLES];
    Laser[] lasers = new Laser[Const.MAX_LASERS];
    int ballCount;
    int ballAlloc;         // 空闲槽分配游标（避免每次从 0 扫描，防 O(n²)）

    float tExpand, tLaser;
    int laserShots = 1;
    float tSeal;
    float tRadiate;        // 辐射道具剩余秒数
    float radiateAcc;      // 辐射产球累计计时
    float tSpawn;          // 孢子道具剩余秒数
    float spawnAcc;        // 孢子产球累计计时
    int clearTimer, shake;

    // ---- 当局统计 ----
    int statPowerups, statBlocks, statBricks, statLasers;
    float statTime;

    // ---- 首页 / 编辑器 ----
    int menuSel;
    int edLevel, edRow, edCol, edBrush, edDirty;
    String edMsg = "";

    Game() {
        for (int i = 0; i < levels.length; i++) levels[i] = new Level();
        for (int i = 0; i < balls.length; i++) balls[i] = new Ball();
        for (int i = 0; i < powerups.length; i++) powerups[i] = new PowerUp();
        for (int i = 0; i < particles.length; i++) particles[i] = new Particle();
        for (int i = 0; i < lasers.length; i++) lasers[i] = new Laser();
    }

    /* 颜色整数 → AWT Color */
    static Color awtColor(int rgb) {
        return new Color((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    }
}
