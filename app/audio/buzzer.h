#pragma once

#include "model/types.h"

// Both audio backends consume 10 ms blocks at 16 kHz, stereo signed 16-bit.
#define BUZZER_RATE   16000
#define BUZZER_FRAMES (BUZZER_RATE / 100)

typedef enum {
    TONE_NONE,
    TONE_TAP,
    TONE_HOLD,
    TONE_ALERT,
    TONE_LOW,
    TONE_CONNECT,
    TONE_DISCONNECT,
    TONE_DONE,
    TONE_SAVED,
    TONE_ERROR
} Tone;

int tone_blocks(Tone tone);
void buzzer_block(int16_t *pcm, unsigned volume, Tone tone, int block);
