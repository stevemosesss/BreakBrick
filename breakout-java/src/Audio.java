import javax.sound.sampled.*;
import java.util.Arrays;

/* ============================================================
 * Audio.java —— 程序化音效（零外部文件，对应 C 版 audio.c）
 * 用 javax.sound.sampled 的 Clip 播放代码合成的 16-bit PCM。
 * 全部预生成；play 异步不阻塞；设备缺失时静默降级。
 * ============================================================ */
final class Audio {
    private static final Audio INST = new Audio();
    static Audio instance() { return INST; }

    private static final float SAMPLE_RATE = 22050f;
    private Clip[] clips;
    private boolean enabled = true;
    private boolean inited = false;

    private Audio() {}

    void init() {
        if (inited) return;
        clips = new Clip[Const.SFX_COUNT];
        try {
            AudioFormat fmt = new AudioFormat(SAMPLE_RATE, 16, 1, true, false);
            clips[Const.SFX_BRICK]   = makeClip(fmt, thud(190, 0.42f));
            clips[Const.SFX_BRICK2]  = makeClip(fmt, thud(215, 0.42f));
            clips[Const.SFX_BRICK3]  = makeClip(fmt, thud(245, 0.42f));
            clips[Const.SFX_PADDLE]  = makeClip(fmt, thud(130, 0.50f));
            clips[Const.SFX_LASER]   = makeClip(fmt, sweep(1400, 260, 0.12f, 0.30f, true));
            clips[Const.SFX_POWERUP] = makeClip(fmt, arp(new double[]{523.25, 659.25, 783.99, 1046.5}, 0.26f, 4));
            clips[Const.SFX_WALL]    = makeClip(fmt, sweep(320, 300, 0.03f, 0.16f, false));
            clips[Const.SFX_LOSE]    = makeClip(fmt, sweep(400, 90, 0.30f, 0.35f, true));
            clips[Const.SFX_CLEAR]   = makeClip(fmt, arp(new double[]{523.25, 659.25, 783.99, 1046.5, 1318.5}, 0.5f, 5));
            inited = true;
        } catch (Exception e) {
            // 无音频设备：静默降级，不影响游戏
            inited = false;
        }
    }

    private static Clip makeClip(AudioFormat fmt, byte[] data) throws Exception {
        Clip c = AudioSystem.getClip();
        c.open(fmt, data, 0, data.length / 2);
        return c;
    }

    /* "彭"声：低频下滑正弦 + 极短噪声瞬态 + 快衰减，85ms */
    private static byte[] thud(double base, double vol) {
        int n = (int) (SAMPLE_RATE * 0.085);
        byte[] out = new byte[n * 2];
        int seed = 0x9E3779B9;
        for (int i = 0; i < n; i++) {
            double t = i / SAMPLE_RATE;
            double u = (double) i / n;
            double phase = 2 * Math.PI * base * t * (1.0 - 0.275 * u);
            double env = Math.exp(-6.0 * u) * (u < 0.01 ? u / 0.01 : 1.0);
            seed = seed * 1664525 + 1013904223;
            double noise = ((seed >>> 16) / 32768.0 - 1.0);
            double click = t < 0.008 ? noise * (1 - t / 0.008) * 0.30 : 0.0;
            double s = (Math.sin(phase) * 0.9 + click) * env * vol;
            s = Math.max(-1, Math.min(1, s));
            short v = (short) (s * 32000);
            out[i * 2] = (byte) (v & 0xFF);
            out[i * 2 + 1] = (byte) ((v >> 8) & 0xFF);
        }
        return out;
    }

    /* 扫频音（方波/正弦可切），用于激光/墙壁/掉球 */
    private static byte[] sweep(double f0, double f1, double dur, double vol, boolean square) {
        int n = (int) (SAMPLE_RATE * dur);
        byte[] out = new byte[n * 2];
        for (int i = 0; i < n; i++) {
            double u = (double) i / n;
            double f = f0 + (f1 - f0) * u;
            double t = i / SAMPLE_RATE;
            double env = (u < 0.04 ? u / 0.04 : 1.0) * Math.pow(1 - u, 1.6);
            double wave = square
                ? (Math.sin(2 * Math.PI * f * t) >= 0 ? 1 : -1)
                : Math.sin(2 * Math.PI * f * t);
            double s = wave * env * vol;
            s = Math.max(-1, Math.min(1, s));
            short v = (short) (s * 32000);
            out[i * 2] = (byte) (v & 0xFF);
            out[i * 2 + 1] = (byte) ((v >> 8) & 0xFF);
        }
        return out;
    }

    /* 琶音（道具/胜利） */
    private static byte[] arp(double[] notes, double dur, int segs) {
        int n = (int) (SAMPLE_RATE * dur);
        byte[] out = new byte[n * 2];
        for (int i = 0; i < n; i++) {
            double u = (double) i / n;
            int seg = Math.min(segs - 1, (int) (u * segs));
            double f = notes[seg];
            double local = u * segs - seg;
            double t = i / SAMPLE_RATE;
            double env = (1 - local) * (u < 0.03 ? u / 0.03 : 1);
            double s = Math.sin(2 * Math.PI * f * t) * env * 0.42;
            s = Math.max(-1, Math.min(1, s));
            short v = (short) (s * 32000);
            out[i * 2] = (byte) (v & 0xFF);
            out[i * 2 + 1] = (byte) ((v >> 8) & 0xFF);
        }
        return out;
    }

    void play(int id) {
        if (!inited || !enabled || id < 0 || id >= clips.length) return;
        Clip c = clips[id];
        if (c == null) return;
        // 从头播放；Clip 本身支持并发重复触发
        if (c.isRunning()) c.stop();
        c.setFramePosition(0);
        c.start();
    }

    void playBrick(int combo) {
        if (combo >= 8) play(Const.SFX_BRICK3);
        else if (combo >= 4) play(Const.SFX_BRICK2);
        else play(Const.SFX_BRICK);
    }

    void setEnabled(boolean on) { enabled = on; }
    boolean isEnabled() { return enabled; }

    void shutdown() {
        if (clips != null) for (Clip c : clips) if (c != null) c.close();
    }
}
