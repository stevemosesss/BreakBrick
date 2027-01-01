/* ============================================================
 * audio.c —— 程序化音效（零外部文件）
 *
 * 用 Windows waveOut API 输出 16-bit PCM，波形全部由代码合成。
 * 每个音效预生成到独立缓冲，播放时用 waveOutWrite 异步提交，
 * 完全不阻塞游戏循环；用缓冲区池避免每次分配内存。
 * ============================================================ */
#include "audio.h"
#include <windows.h>
#include <math.h>
#include <string.h>

#define SAMPLE_RATE 22050
#define BITS        16
#define CHANNELS    1
#define MAX_SFX_MS  400
#define SFX_BYTES   (SAMPLE_RATE * CHANNELS * (BITS / 8) * MAX_SFX_MS / 1000)
#define POOL_SIZE   8               /* 同时播放的缓冲数（复音） */

typedef struct {
    HWAVEOUT    hwo;
    WAVEHDR     hdrs[POOL_SIZE];
    short       bufs[POOL_SIZE][SFX_BYTES / 2];
    int         used[POOL_SIZE];
    int         next;
    short       sfx[SFX_COUNT][SFX_BYTES / 2];  /* 预合成波形 */
    int         sfx_len[SFX_COUNT];              /* 样本数 */
    int         enabled;
} Audio;

static Audio g_a;

/* ---------- 波形合成工具 ---------- */
typedef double (*WaveFn)(double t, double f, double phase);

static double sine_w(double t, double f, double p) { (void)p; return sin(2 * 3.14159265 * f * t); }
static double square_w(double t, double f, double p)
{ (void)p; return sin(2 * 3.14159265 * f * t) >= 0 ? 1.0 : -1.0; }
static double tri_w(double t, double f, double p)
{ (void)p; { double x = f * t; x -= floor(x); return 4 * fabs(x - 0.5) - 1; } }

/* 生成一段带 ADSR 包络的波形到 g_a.sfx[id] */
static void synth(int id, double dur_ms, WaveFn fn,
                  double f0, double f1, double vol, int sweep)
{
    int n = (int)(SAMPLE_RATE * dur_ms / 1000.0);
    int i;
    if (n > SFX_BYTES / 2) n = SFX_BYTES / 2;
    for (i = 0; i < n; i++) {
        double t = (double)i / SAMPLE_RATE;
        double u = (double)i / n;              /* 0..1 进度 */
        double f = sweep ? (f0 + (f1 - f0) * u) : f0;
        double env;
        double s;
        /* 快速起音 + 指数衰减，避免爆音 */
        if (u < 0.04) env = u / 0.04;
        else env = pow(1.0 - (u - 0.04) / 0.96, 1.6);
        if (env < 0) env = 0;
        s = fn(t, f, 0.0) * env * vol;
        if (s > 1.0) s = 1.0;
        if (s < -1.0) s = -1.0;
        g_a.sfx[id][i] = (short)(s * 32000.0);
    }
    g_a.sfx_len[id] = n;
}

/* "彭"声：低频下滑正弦 + 极短噪声瞬态 + 快速衰减。
   模拟短促的闷响打击声（像手指弹/小鼓），不做升频扫频，避免电子尖音。
   base 决定音高，三档连击只做小幅音高/时长差异。 */
static void synth_thud(int id, double base, double vol)
{
    int n = (int)(SAMPLE_RATE * 0.085);   /* 85ms，短促 */
    int i;
    unsigned int seed = 0x9E3779B9u ^ (unsigned int)id;
    if (n > SFX_BYTES / 2) n = SFX_BYTES / 2;
    for (i = 0; i < n; i++) {
        double t = (double)i / SAMPLE_RATE;
        double u = (double)i / n;                    /* 0..1 */
        /* 频率线性下滑 base→0.45base 的相位积分：base*t*(1 - 0.55*u/2) */
        double phase = 2 * 3.14159265 * base * t * (1.0 - 0.275 * u);
        double env = exp(-6.0 * u) * (u < 0.01 ? u / 0.01 : 1.0);  /* 极快起音+快衰减 */
        /* 前 8ms 加一点噪声瞬态，模拟敲击的"啪"，之后迅速消失 */
        seed = seed * 1664525u + 1013904223u;
        double noise = ((double)(seed >> 16) / 32768.0 - 1.0);
        double click = (t < 0.008) ? noise * (1.0 - t / 0.008) * 0.30 : 0.0;
        double s = (sin(phase) * 0.9 + click) * env * vol;
        if (s > 1.0) s = 1.0;
        if (s < -1.0) s = -1.0;
        g_a.sfx[id][i] = (short)(s * 32000.0);
    }
    g_a.sfx_len[id] = n;
}

/* 道具音：三连上升琶音（C5-E5-G5） */
static void synth_arp(int id)
{
    int n = (int)(SAMPLE_RATE * 0.26);
    int i;
    static const double notes[] = { 523.25, 659.25, 783.99, 1046.5 };
    if (n > SFX_BYTES / 2) n = SFX_BYTES / 2;
    for (i = 0; i < n; i++) {
        double t = (double)i / SAMPLE_RATE;
        double u = (double)i / n;
        int seg = (int)(u * 4.0);
        double f = notes[seg < 4 ? seg : 3];
        double local = u * 4.0 - seg;          /* 该音内部的 0..1 */
        double env = (1.0 - local) * (u < 0.03 ? u / 0.03 : 1.0);
        double s = sine_w(t, f, 0.0) * env * 0.42;
        g_a.sfx[id][i] = (short)(s * 32000.0);
    }
    g_a.sfx_len[id] = n;
}

/* 胜利音：更长更亮的琶音 */
static void synth_win(int id)
{
    int n = (int)(SAMPLE_RATE * 0.5);
    int i;
    static const double notes[] = { 523.25, 659.25, 783.99, 1046.5, 1318.5 };
    if (n > SFX_BYTES / 2) n = SFX_BYTES / 2;
    for (i = 0; i < n; i++) {
        double t = (double)i / SAMPLE_RATE;
        double u = (double)i / n;
        int seg = (int)(u * 5.0);
        double f = notes[seg < 5 ? seg : 4];
        double local = u * 5.0 - seg;
        double env = (1.0 - local * 0.8) * (u < 0.02 ? u / 0.02 : 1.0);
        double s = (sine_w(t, f, 0.0) * 0.7 + tri_w(t, f * 2, 0.0) * 0.3) * env * 0.4;
        g_a.sfx[id][i] = (short)(s * 32000.0);
    }
    g_a.sfx_len[id] = n;
}

/* 合成全部音效 */
static void synth_all(void)
{
    /* 砖块碰撞："彭"声三档，仅音高微差，不再是电子升频尖音 */
    synth_thud(SFX_BRICK,  190, 0.42);
    synth_thud(SFX_BRICK2, 215, 0.42);
    synth_thud(SFX_BRICK3, 245, 0.42);
    synth_thud(SFX_PADDLE, 130, 0.50);  /* 挡板击球：更低沉的"彭" */
    synth(SFX_LASER,  120,  square_w, 1400,  260,  0.28, 1);  /* pew */
    synth_arp(SFX_POWERUP);
    synth(SFX_WALL,    30,  sine_w,   320,   300,  0.18, 0);
    synth_win(SFX_CLEAR);
    /* SFX_LOSE 单独合成到其槽 */
    {
        int n = (int)(SAMPLE_RATE * 0.30), i;
        for (i = 0; i < n && i < SFX_BYTES / 2; i++) {
            double t = (double)i / SAMPLE_RATE;
            double u = (double)i / n;
            double s = tri_w(t, 400 - 300 * u, 0.0) * (1.0 - u) * 0.35;
            g_a.sfx[SFX_LOSE][i] = (short)(s * 32000.0);
        }
        g_a.sfx_len[SFX_LOSE] = n < SFX_BYTES / 2 ? n : SFX_BYTES / 2;
    }
}

int audio_init(void)
{
    WAVEFORMATEX fmt;
    int i;

    memset(&g_a, 0, sizeof(g_a));
    g_a.enabled = 1;

    fmt.wFormatTag      = WAVE_FORMAT_PCM;
    fmt.nChannels       = CHANNELS;
    fmt.nSamplesPerSec  = SAMPLE_RATE;
    fmt.nAvgBytesPerSec = SAMPLE_RATE * CHANNELS * (BITS / 8);
    fmt.nBlockAlign     = CHANNELS * (BITS / 8);
    fmt.wBitsPerSample  = BITS;
    fmt.cbSize          = 0;

    if (waveOutOpen(&g_a.hwo, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        return 0;                    /* 无音频设备时静默降级，不影响游戏 */

    synth_all();

    for (i = 0; i < POOL_SIZE; i++) {
        memset(&g_a.hdrs[i], 0, sizeof(WAVEHDR));
        g_a.hdrs[i].lpData         = (LPSTR)g_a.bufs[i];
        g_a.hdrs[i].dwBufferLength = SFX_BYTES;
        g_a.hdrs[i].dwFlags        = 0;
        g_a.hdrs[i].dwLoops        = 0;
        g_a.used[i] = 0;
    }
    return 1;
}

void audio_shutdown(void)
{
    int i;
    if (!g_a.hwo) return;
    waveOutReset(g_a.hwo);
    for (i = 0; i < POOL_SIZE; i++) {
        if (g_a.used[i]) {
            waveOutUnprepareHeader(g_a.hwo, &g_a.hdrs[i], sizeof(WAVEHDR));
            g_a.used[i] = 0;
        }
    }
    waveOutClose(g_a.hwo);
    g_a.hwo = NULL;
}

void audio_play(SoundId id)
{
    int i, slot = -1;
    int len;
    if (!g_a.hwo || !g_a.enabled || id < 0 || id >= SFX_COUNT) return;

    /* 先回收已播放完成的缓冲（只在 WHDR_DONE 时 unprepare，
       绝不对正在播放的缓冲动手，否则会串音/杂音） */
    for (i = 0; i < POOL_SIZE; i++) {
        if (g_a.used[i] && (g_a.hdrs[i].dwFlags & WHDR_DONE)) {
            if (waveOutUnprepareHeader(g_a.hwo, &g_a.hdrs[i], sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
                g_a.used[i] = 0;
        }
    }
    /* 找一个空闲槽；全部忙时丢弃本次音效。
       抢占正在播放的缓冲会覆盖声音数据产生"不该响的杂音"，
       短促音效丢失一次远好过串音。 */
    for (i = 0; i < POOL_SIZE; i++) {
        int k = (g_a.next + i) % POOL_SIZE;
        if (!g_a.used[k]) { slot = k; break; }
    }
    if (slot < 0) return;
    g_a.next = (slot + 1) % POOL_SIZE;

    len = g_a.sfx_len[id];
    memcpy(g_a.bufs[slot], g_a.sfx[id], len * 2);
    memset(&g_a.hdrs[slot], 0, sizeof(WAVEHDR));
    g_a.hdrs[slot].lpData         = (LPSTR)g_a.bufs[slot];
    g_a.hdrs[slot].dwBufferLength = len * 2;
    g_a.hdrs[slot].dwFlags        = 0;
    if (waveOutPrepareHeader(g_a.hwo, &g_a.hdrs[slot], sizeof(WAVEHDR)) == MMSYSERR_NOERROR) {
        if (waveOutWrite(g_a.hwo, &g_a.hdrs[slot], sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
            g_a.used[slot] = 1;
    }
}

void audio_play_brick(int combo)
{
    /* 连击越高音调越亮：切换三个预合成的变体 */
    if (combo >= 8)      audio_play(SFX_BRICK3);
    else if (combo >= 4) audio_play(SFX_BRICK2);
    else                 audio_play(SFX_BRICK);
}

void audio_set_enabled(int on) { g_a.enabled = on ? 1 : 0; }
int  audio_is_enabled(void) { return g_a.enabled; }
