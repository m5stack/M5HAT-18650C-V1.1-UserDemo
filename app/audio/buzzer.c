#include "audio/buzzer.h"
#include <math.h>

int tone_blocks(Tone tone)
{
    switch (tone) {
        case TONE_TAP:
            return 7;
        case TONE_HOLD:
            return 17;  // 164 ms plus silence to finish the last block.
        case TONE_DONE:
            return 42;
        case TONE_ALERT:
            return 38;
        case TONE_LOW:
            return 32;
        case TONE_CONNECT:
        case TONE_DISCONNECT:
            return 22;
        case TONE_SAVED:
            return 9;
        case TONE_ERROR:
            return 14;
        default:
            return 0;
    }
}

// Wood tap: the higher resonances fade faster than the fundamental.
static inline float wood_tap(int pos, int duration_ms, float hz)
{
    const int frames = duration_ms * BUZZER_RATE / 1000;
    const int attack = 3 * BUZZER_RATE / 1000;
    if (pos < 0 || pos >= frames) return 0.f;

    float progress = (float)pos / frames;
    float level    = pos < attack ? (float)pos / attack : (float)(frames - 1 - pos) / (frames - 1 - attack);
    float envelope = level * level * (3.f - 2.f * level) * expf(-2.8f * progress);
    float phase    = 6.2831853f * pos / BUZZER_RATE * (hz + 42.f - 21.f * progress);
    float body     = sinf(phase);
    body += 0.24f * expf(-1.36f * progress) * sinf(1.68f * phase);
    body += 0.08f * expf(-2.88f * progress) * sinf(2.44f * phase);
    return envelope * body;
}

void buzzer_block(int16_t *pcm, unsigned volume, Tone tone, int block)
{
    const float gain = volume * (volume + 100) / 20000.f;
    for (int i = 0; i < BUZZER_FRAMES; ++i) {
        int pos = block * BUZZER_FRAMES + i;
        float sample;
        if (tone == TONE_DONE || tone == TONE_ALERT) {
            bool done = tone == TONE_DONE;
            int index = block / 13;
            float hz  = done ? 540.f + 120.f * index : 830.f;
            sample    = (done ? 7600.f : 11500.f) * wood_tap(pos - index * 13 * BUZZER_FRAMES, done ? 130 : 100, hz);
        } else if (tone == TONE_LOW) {
            sample = 9900.f * wood_tap(pos % (20 * BUZZER_FRAMES), 110, 465);
        } else if (tone == TONE_CONNECT || tone == TONE_DISCONNECT) {
            bool high = (block >= 10) == (tone == TONE_CONNECT);
            sample    = 7800.f * wood_tap(pos - (block >= 10 ? 10 * BUZZER_FRAMES : 0), 100, high ? 720 : 510);
        } else if (tone == TONE_SAVED || tone == TONE_ERROR) {
            sample = 8100.f * wood_tap(pos, tone == TONE_SAVED ? 90 : 140, tone == TONE_SAVED ? 780 : 355);
        } else if (tone == TONE_HOLD) {
            const int second_tap = 74 * BUZZER_RATE / 1000;
            sample               = 8175.f * (0.65f * wood_tap(pos, 60, 560.f) + wood_tap(pos - second_tap, 90, 750.f));
        } else {
            sample = 8708.f * wood_tap(pos, 70, 640.f);
        }
        pcm[2 * i] = pcm[2 * i + 1] = (int16_t)(sample * gain);
    }
}
