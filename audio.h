#ifndef JUMP_AUDIO_H
#define JUMP_AUDIO_H

/* ============================================================================
 * audio.h —— 纯 C 内存合成 WAV 音效模块（零外部音频文件依赖）
 * 原理：启动时在堆内存写入标准 44 字节 RIFF/WAVE 文件头与 16-bit PCM 波形，
 *       通过 Windows winmm.lib 的 PlaySoundA(SND_MEMORY | SND_ASYNC) 播放。
 * ============================================================================ */

typedef enum {
    SFX_CLICK = 0,      /* UI 按钮点击 */
    SFX_CHARGE_0,       /* 蓄力滴答 1 档 */
    SFX_CHARGE_1,       /* 蓄力滴答 2 档 */
    SFX_CHARGE_2,       /* 蓄力滴答 3 档 */
    SFX_CHARGE_3,       /* 蓄力滴答 4 档 */
    SFX_CHARGE_4,       /* 蓄力滴答 5 档 */
    SFX_JUMP,           /* 松手起跳上滑音 */
    SFX_LAND,           /* 普通落地清脆木琴音 */
    SFX_COMBO_0,        /* 连击 C 大调音阶 C5 */
    SFX_COMBO_1,        /* D5 */
    SFX_COMBO_2,        /* E5 */
    SFX_COMBO_3,        /* F5 */
    SFX_COMBO_4,        /* G5 */
    SFX_COMBO_5,        /* A5 */
    SFX_COMBO_6,        /* B5 */
    SFX_COMBO_7,        /* C6 */
    SFX_BONUS,          /* 彩蛋触发三和弦琶音 */
    SFX_FAIL,           /* 失败下滑音 */
    SFX_COUNT
} SfxId;

/* 启动初始化：在堆内存中合成全部 WAV 音效缓冲区 */
void audio_init(void);

/* 退出清理：停止播放并释放全部 heap 内存 */
void audio_cleanup(void);

/* 播放指定音效（enabled==0 时静音跳过） */
void audio_play(SfxId id, int enabled);

/* 按中心连击次数（1~8+）播放递增 C 大调音阶 */
void audio_play_combo(int combo, int enabled);

/* 按当前蓄力进度 [0.0, 1.0] 播放音调逐步抬升的蓄力滴答声 */
void audio_play_charge_tick(double ratio, int enabled);

#endif /* JUMP_AUDIO_H */
