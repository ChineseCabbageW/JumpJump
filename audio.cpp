/* ============================================================================
 * audio.cpp —— 纯 C 内存 PCM WAV 波形合成器与异步播放实现
 * ============================================================================ */

#include "config.h"
#include "audio.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>

#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif

#define AUDIO_SAMPLE_RATE 22050

/* 标准 44 字节 RIFF/WAVE PCM 文件头（1 字节对齐） */
#pragma pack(push, 1)
typedef struct {
    char     riff[4];         /* "RIFF" */
    uint32_t chunk_size;      /* 36 + data_size */
    char     wave[4];         /* "WAVE" */
    char     fmt[4];          /* "fmt " */
    uint32_t subchunk1_size;  /* 16 for PCM */
    uint16_t audio_format;    /* 1 = Linear PCM */
    uint16_t num_channels;    /* 1 = 单声道 */
    uint32_t sample_rate;     /* 22050 Hz */
    uint32_t byte_rate;       /* sample_rate * 2 */
    uint16_t block_align;     /* 2 bytes */
    uint16_t bits_per_sample; /* 16 bit */
    char     data[4];         /* "data" */
    uint32_t data_size;       /* 样本字节数 */
} WavHeader;
#pragma pack(pop)

/* 内存 WAV 缓冲区表 */
static unsigned char* g_sfx_buf[SFX_COUNT] = { NULL };

/* 写入 WAV 头并返回指向 PCM 样本数组的指针 */
static int16_t* alloc_wav_buffer(int num_samples, unsigned char** out_raw) {
    uint32_t data_bytes = (uint32_t)num_samples * sizeof(int16_t);
    unsigned char* raw = (unsigned char*)malloc(sizeof(WavHeader) + data_bytes);
    WavHeader* hdr;

    if (raw == NULL) {
        *out_raw = NULL;
        return NULL;
    }

    hdr = (WavHeader*)raw;
    memcpy(hdr->riff, "RIFF", 4);
    hdr->chunk_size = 36u + data_bytes;
    memcpy(hdr->wave, "WAVE", 4);
    memcpy(hdr->fmt, "fmt ", 4);
    hdr->subchunk1_size = 16u;
    hdr->audio_format = 1u;
    hdr->num_channels = 1u;
    hdr->sample_rate = AUDIO_SAMPLE_RATE;
    hdr->byte_rate = AUDIO_SAMPLE_RATE * 2u;
    hdr->block_align = 2u;
    hdr->bits_per_sample = 16u;
    memcpy(hdr->data, "data", 4);
    hdr->data_size = data_bytes;

    *out_raw = raw;
    return (int16_t*)(raw + sizeof(WavHeader));
}

/* 合成扫频正弦波（带快速淡入与指数衰减包络，避免爆音） */
static unsigned char* synth_sweep(double f_start, double f_end,
                                  double duration_s, double volume,
                                  double decay_rate, int add_harmonic) {
    int num_samples = (int)(AUDIO_SAMPLE_RATE * duration_s);
    unsigned char* raw = NULL;
    int16_t* samples = alloc_wav_buffer(num_samples, &raw);
    double phase = 0.0;
    int i;

    if (samples == NULL) return NULL;

    for (i = 0; i < num_samples; i++) {
        double t = (double)i / (double)AUDIO_SAMPLE_RATE;
        double u = (double)i / (double)num_samples;
        double freq = f_start + (f_end - f_start) * u;
        double attack = (t < 0.006) ? (t / 0.006) : 1.0;
        double env = attack * exp(-decay_rate * u) * (1.0 - u * 0.25);
        double wave;
        double val;

        phase += 2.0 * JUMP_PI * freq / (double)AUDIO_SAMPLE_RATE;
        wave = sin(phase);
        if (add_harmonic) {
            wave = wave * 0.78 + sin(phase * 2.0) * 0.22;
        }
        val = wave * env * volume * 30000.0;
        if (val > 32767.0) val = 32767.0;
        if (val < -32768.0) val = -32768.0;
        samples[i] = (int16_t)val;
    }
    return raw;
}

/* 合成彩蛋三和弦琶音（C5 -> E5 -> G5 -> C6 依次叠加） */
static unsigned char* synth_bonus_chord(void) {
    static const double notes[4] = { 523.25, 659.25, 783.99, 1046.50 };
    double duration_s = 0.38;
    int num_samples = (int)(AUDIO_SAMPLE_RATE * duration_s);
    unsigned char* raw = NULL;
    int16_t* samples = alloc_wav_buffer(num_samples, &raw);
    int i, n;

    if (samples == NULL) return NULL;

    for (i = 0; i < num_samples; i++) {
        double t = (double)i / (double)AUDIO_SAMPLE_RATE;
        double mix = 0.0;
        double val;

        for (n = 0; n < 4; n++) {
            double start_t = n * 0.055;
            if (t >= start_t) {
                double lt = t - start_t;
                double attack = (lt < 0.005) ? (lt / 0.005) : 1.0;
                double env = attack * exp(-6.5 * lt);
                mix += sin(2.0 * JUMP_PI * notes[n] * lt) * env * 0.32;
            }
        }
        val = mix * 30000.0;
        if (val > 32767.0) val = 32767.0;
        if (val < -32768.0) val = -32768.0;
        samples[i] = (int16_t)val;
    }
    return raw;
}

void audio_init(void) {
    static const double scale_hz[8] = {
        523.25, 587.33, 659.25, 698.46, 783.99, 880.00, 987.77, 1046.50
    };
    int i;

    g_sfx_buf[SFX_CLICK] = synth_sweep(920.0, 740.0, 0.045, 0.35, 6.0, 0);

    for (i = 0; i < 5; i++) {
        double f = 260.0 + i * 95.0;
        g_sfx_buf[SFX_CHARGE_0 + i] = synth_sweep(f, f * 1.08, 0.055, 0.25, 5.5, 0);
    }

    g_sfx_buf[SFX_JUMP]  = synth_sweep(310.0, 620.0, 0.11, 0.42, 3.8, 0);
    g_sfx_buf[SFX_LAND]  = synth_sweep(460.0, 420.0, 0.11, 0.45, 5.5, 1);

    for (i = 0; i < 8; i++) {
        g_sfx_buf[SFX_COMBO_0 + i] = synth_sweep(scale_hz[i], scale_hz[i] * 1.01,
                                                 0.17, 0.50, 4.5, 1);
    }

    g_sfx_buf[SFX_BONUS] = synth_bonus_chord();
    g_sfx_buf[SFX_FAIL]  = synth_sweep(390.0, 115.0, 0.32, 0.48, 2.8, 0);
}

void audio_cleanup(void) {
    int i;
    PlaySoundA(NULL, NULL, 0);
    for (i = 0; i < SFX_COUNT; i++) {
        if (g_sfx_buf[i] != NULL) {
            free(g_sfx_buf[i]);
            g_sfx_buf[i] = NULL;
        }
    }
}

void audio_play(SfxId id, int enabled) {
    if (!enabled) return;
    if (id < 0 || id >= SFX_COUNT) return;
    if (g_sfx_buf[id] == NULL) return;
    PlaySoundA((LPCSTR)g_sfx_buf[id], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void audio_play_combo(int combo, int enabled) {
    int idx = combo - 1;
    if (idx < 0) idx = 0;
    if (idx > 7) idx = 7;
    audio_play((SfxId)(SFX_COMBO_0 + idx), enabled);
}

void audio_play_charge_tick(double ratio, int enabled) {
    int idx = (int)(ratio * 4.99);
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    audio_play((SfxId)(SFX_CHARGE_0 + idx), enabled);
}
