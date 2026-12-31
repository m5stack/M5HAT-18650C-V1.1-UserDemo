#pragma once

#include "model/types.h"

typedef struct {
    bool portrait, candidate, tracking, raised;
    uint32_t since, last, activity, updated;
    bool face_down, shock, sleeping, slow, tapped;
    uint32_t face_at, tap_at, last_frame;
} Motion;
extern const unsigned sleep_seconds[5];

void motion_sample(Motion *motion, float x, float y, float z, uint32_t now);
void motion_tick(Model *m);
bool frame_due(Model *m);
