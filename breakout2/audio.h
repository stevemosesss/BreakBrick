#ifndef AUDIO_H
#define AUDIO_H

/* 程序化音效 ID：全部用代码合成 PCM，无外部音频文件 */
typedef enum {
    SFX_BRICK = 0,      /* 砖块碰撞：短促 tick */
    SFX_BRICK2,         /* 砖块碰撞（连击变体 1） */
    SFX_BRICK3,         /* 砖块碰撞（连击变体 2） */
    SFX_PADDLE,         /* 挡板击球：低频 pong */
    SFX_LASER,          /* 激光发射：下降扫频 pew */
    SFX_POWERUP,        /* 拾取道具：上升琶音 */
    SFX_WALL,           /* 墙壁反弹：轻微 tick */
    SFX_LOSE,           /* 掉球：下降音 */
    SFX_CLEAR,          /* 过关：胜利琶音 */
    SFX_COUNT
} SoundId;

int  audio_init(void);              /* 打开波形设备，预合成所有音效 */
void audio_shutdown(void);          /* 关闭设备 */
void audio_play(SoundId id);        /* 异步播放（不阻塞游戏循环） */
void audio_play_brick(int combo);   /* 砖块音效，连击越高音越亮 */
void audio_set_enabled(int on);     /* 开/关音效 */
int  audio_is_enabled(void);

#endif /* AUDIO_H */
