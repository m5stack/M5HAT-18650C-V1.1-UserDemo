#pragma once

#include "model/types.h"

#define HISTORY 120
#define WINDOWS 5

// Each time bucket preserves short peaks even on the 2-hour display.
typedef struct {
    float mean[3], low[3], high[3];
    uint16_t samples;
    bool gap;
} Bucket;
typedef struct {
    Bucket points[HISTORY];
    int head, count;
    uint32_t start, revision;
} Trace;
extern const unsigned trace_ms[WINDOWS];

void history_push(Model *m, Sample point, uint32_t now);
