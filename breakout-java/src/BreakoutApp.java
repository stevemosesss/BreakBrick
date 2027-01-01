import javax.swing.*;
import java.awt.*;
import java.awt.event.*;
import java.nio.file.Paths;

/* ============================================================
 * BreakoutApp.java —— Swing 主窗口 / 固定步长循环 / 键鼠输入
 * 用法：java BreakoutApp          （水平版，挡板只跟鼠标 X）
 *       java BreakoutApp free    （2D 版，挡板跟鼠标 X+Y）
 * 游戏中按 M 可随时切换。
 * ============================================================ */
public class BreakoutApp extends JPanel implements Runnable {
    private final Game g = new Game();
    private final Renderer renderer = new Renderer(g);
    private final Audio audio = Audio.instance();
    private volatile boolean running = true;
    private Thread loopThread;

    // 键盘边沿检测
    private final boolean[] keyNow = new boolean[256];
    private final boolean[] keyPrev = new boolean[256];
    private int mouseLogicX = -1, mouseLogicY = -1;  // 逻辑坐标
    private boolean mouseMoved = false;

    // 渲染缩放
    private double scale = 1.0;
    private int offx = 0, offy = 0;

    public BreakoutApp(boolean freeMode) {
        setPreferredSize(new Dimension(g.screenW, g.screenH));
        setBackground(new Color(0x0E1117));
        setFocusable(true);

        Config.load(g, Paths.get("levels.txt").toString());
        if (freeMode) GameLogic.setPaddleMode(g, Const.PADDLE_FREE);
        GameLogic.enterMenu(g);
        audio.init();

        // 键盘监听：注册到自身 + 窗口根面板，确保焦点无论落在哪都能收到
        KeyAdapter keyAdapter = new KeyAdapter() {
            @Override public void keyPressed(KeyEvent e) { keyNow[e.getKeyCode() & 0xFF] = true; }
            @Override public void keyReleased(KeyEvent e) { keyNow[e.getKeyCode() & 0xFF] = false; }
        };
        addKeyListener(keyAdapter);
        KeyboardFocusManager.getCurrentKeyboardFocusManager()
            .addKeyEventDispatcher(e -> {
                if (e.getID() == KeyEvent.KEY_PRESSED) keyNow[e.getKeyCode() & 0xFF] = true;
                else if (e.getID() == KeyEvent.KEY_RELEASED) keyNow[e.getKeyCode() & 0xFF] = false;
                return false;   // 继续分发
            });

        // 鼠标移动 → 逻辑坐标
        addMouseMotionListener(new MouseMotionAdapter() {
            @Override public void mouseMoved(MouseEvent e) { updateMouse(e); }
            @Override public void mouseDragged(MouseEvent e) { updateMouse(e); }
        });
        // 鼠标点击
        addMouseListener(new MouseAdapter() {
            @Override public void mousePressed(MouseEvent e) {
                requestFocusInWindow();
                updateMouse(e);
                handleClick(e.getButton());
            }
        });
    }

    private void updateMouse(MouseEvent e) {
        int cx = e.getX(), cy = e.getY();
        mouseLogicX = (int) ((cx - offx) / scale);
        mouseLogicY = (int) ((cy - offy) / scale);
        mouseMoved = true;
    }

    /* 调用方在尺寸变化时重算缩放 */
    private void recalcScale(int cw, int ch) {
        if (cw <= 0 || ch <= 0) return;
        double sx = (double) cw / g.screenW;
        double sy = (double) ch / g.screenH;
        scale = Math.min(sx, sy);
        offx = (int) ((cw - g.screenW * scale) * 0.5);
        offy = (int) ((ch - g.screenH * scale) * 0.5);
    }

    /* ---------- 输入处理 ---------- */
    private boolean pressed(int keyCode) {
        int k = keyCode & 0xFF;
        return keyNow[k] && !keyPrev[k];
    }

    private void handleInput() {
        int[] keys = {KeyEvent.VK_UP, KeyEvent.VK_DOWN, KeyEvent.VK_LEFT, KeyEvent.VK_RIGHT,
                      KeyEvent.VK_ENTER, KeyEvent.VK_SPACE, KeyEvent.VK_ESCAPE, KeyEvent.VK_P,
                      KeyEvent.VK_R, KeyEvent.VK_M, KeyEvent.VK_N,
                      KeyEvent.VK_1, KeyEvent.VK_2, KeyEvent.VK_3, KeyEvent.VK_4, KeyEvent.VK_0,
                      KeyEvent.VK_OPEN_BRACKET, KeyEvent.VK_CLOSE_BRACKET,
                      KeyEvent.VK_A, KeyEvent.VK_D, KeyEvent.VK_W, KeyEvent.VK_S};

        switch (g.state) {
            case MENU:
                if (pressed(KeyEvent.VK_UP)) g.menuSel = Math.max(0, g.menuSel - 1);
                if (pressed(KeyEvent.VK_DOWN)) g.menuSel = Math.min(2, g.menuSel + 1);
                if (pressed(KeyEvent.VK_ENTER)) activateMenu(g.menuSel);
                break;
            case EDITOR:
                if (pressed(KeyEvent.VK_UP)) GameLogic.editorMove(g, -1, 0);
                if (pressed(KeyEvent.VK_DOWN)) GameLogic.editorMove(g, 1, 0);
                if (pressed(KeyEvent.VK_LEFT)) GameLogic.editorMove(g, 0, -1);
                if (pressed(KeyEvent.VK_RIGHT)) GameLogic.editorMove(g, 0, 1);
                if (pressed(KeyEvent.VK_1)) GameLogic.editorSetBrush(g, 1);
                if (pressed(KeyEvent.VK_2)) GameLogic.editorSetBrush(g, 2);
                if (pressed(KeyEvent.VK_3)) GameLogic.editorSetBrush(g, 3);
                if (pressed(KeyEvent.VK_4)) GameLogic.editorSetBrush(g, 4);
                if (pressed(KeyEvent.VK_0)) GameLogic.editorSetBrush(g, 0);
                if (pressed(KeyEvent.VK_SPACE)) GameLogic.editorPaint(g, g.edRow, g.edCol, false);
                if (pressed(KeyEvent.VK_OPEN_BRACKET)) GameLogic.editorSwitchLevel(g, -1);
                if (pressed(KeyEvent.VK_CLOSE_BRACKET)) GameLogic.editorSwitchLevel(g, 1);
                if (pressed(KeyEvent.VK_ENTER)) GameLogic.editorSave(g);
                if (pressed(KeyEvent.VK_ESCAPE)) GameLogic.enterMenu(g);
                break;
            default:
                // 游戏中
                if (pressed(KeyEvent.VK_M)) {
                    GameLogic.setPaddleMode(g,
                        g.paddleMode == Const.PADDLE_FREE ? Const.PADDLE_HORIZONTAL : Const.PADDLE_FREE);
                }
                if (pressed(KeyEvent.VK_P)) {
                    if (g.state == State.PLAY) g.state = State.PAUSE;
                    else if (g.state == State.PAUSE) g.state = State.PLAY;
                }
                if (pressed(KeyEvent.VK_R)) GameLogic.start(g);
                if (pressed(KeyEvent.VK_ESCAPE)) GameLogic.enterMenu(g);

                if (pressed(KeyEvent.VK_SPACE)) {
                    if (g.state == State.READY) GameLogic.launch(g);
                    else if (g.state == State.PLAY && g.tLaser > 0) GameLogic.fireLaser(g);
                }

                // 键盘方向微调（与鼠标叠加）
                int dx = 0, dy = 0;
                if (keyNow[KeyEvent.VK_LEFT & 0xFF] || keyNow[KeyEvent.VK_A & 0xFF]) dx -= 1;
                if (keyNow[KeyEvent.VK_RIGHT & 0xFF] || keyNow[KeyEvent.VK_D & 0xFF]) dx += 1;
                if (keyNow[KeyEvent.VK_UP & 0xFF] || keyNow[KeyEvent.VK_W & 0xFF]) dy -= 1;
                if (keyNow[KeyEvent.VK_DOWN & 0xFF] || keyNow[KeyEvent.VK_S & 0xFF]) dy += 1;
                if (dx != 0 || dy != 0) GameLogic.movePaddle(g, Const.STEP_MS / 1000f, dx, dy);

                // 鼠标瞄准
                if (mouseMoved && mouseLogicX >= 0)
                    GameLogic.aimPaddle(g, mouseLogicX, mouseLogicY);
                break;
        }

        // 更新边沿（本帧末）
        System.arraycopy(keyNow, 0, keyPrev, 0, keyNow.length);
    }

    private void activateMenu(int sel) {
        switch (sel) {
            case 0: GameLogic.start(g); break;
            case 1: GameLogic.enterEditor(g); break;
            case 2: System.exit(0); break;
            default: break;
        }
    }

    private void handleClick(int button) {
        if (g.state == State.MENU && mouseLogicX >= 0) {
            int idx = renderer.menuIndexAt(mouseLogicX, mouseLogicY);
            if (idx >= 0) { g.menuSel = idx; activateMenu(idx); }
        } else if (g.state == State.EDITOR && mouseLogicX >= 0) {
            int[] cell = renderer.editorCellAt(mouseLogicX, mouseLogicY);
            if (cell != null) GameLogic.editorPaint(g, cell[0], cell[1], button == MouseEvent.BUTTON3);
        }
    }

    /* ---------- 固定步长循环 ---------- */
    @Override public void run() {
        long last = System.nanoTime();
        double acc = 0, renderAcc = 0;
        final double renderInterval = 1000.0 / 60.0;

        while (running) {
            long now = System.nanoTime();
            double frameMs = (now - last) / 1_000_000.0;
            last = now;
            acc += frameMs;
            if (acc > 250) acc = 250;

            handleInput();
            while (acc >= Const.STEP_MS) {
                GameLogic.update(g, Const.STEP_MS / 1000f);
                acc -= Const.STEP_MS;
            }

            renderAcc += frameMs;
            if (renderAcc >= renderInterval) {
                repaint();
                while (renderAcc >= renderInterval) renderAcc -= renderInterval;
            }

            try { Thread.sleep(1); } catch (InterruptedException e) { break; }
        }
    }

    @Override protected void paintComponent(Graphics gr) {
        super.paintComponent(gr);
        Graphics2D g2 = (Graphics2D) gr.create();
        int cw = getWidth(), ch = getHeight();
        recalcScale(cw, ch);
        renderer.draw(g2, cw, ch, scale, offx, offy);
        g2.dispose();
    }

    /* ---------- 入口 ---------- */
    public static void main(String[] args) {
        boolean freeMode = args.length > 0 && "free".equalsIgnoreCase(args[0]);
        SwingUtilities.invokeLater(() -> {
            JFrame frame = new JFrame("像素打砖块 · 流畅音效版（Java）");
            frame.setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
            BreakoutApp app = new BreakoutApp(freeMode);
            frame.setContentPane(app);
            frame.pack();
            frame.setResizable(true);
            frame.setLocationRelativeTo(null);
            frame.setVisible(true);
            app.requestFocusInWindow();

            app.loopThread = new Thread(app, "game-loop");
            app.loopThread.setDaemon(true);
            app.loopThread.start();
        });
    }
}
