#pragma once

#include "model/types.h"

typedef enum { PHASE_NONE, PHASE_CC, PHASE_CV, PHASE_DONE } ChargePhase;
typedef struct {
    unsigned target_mv;
    uint32_t elapsed_ms, cv_ms;
    double mah;
    Sample before, after;
    float rested_v;
} ChargeReport;

typedef struct {
    ChargePhase phase;
    ChargeReport active;
    uint32_t near_ms, after_ms, rest_ms, flow_ms, trend_ms, offline_ms;
    float fast_ma, slow_ma, trend_start, taper_minutes;
    bool settling, waiting_rest, continuous_cv;
    uint32_t learned_cv_ms;
    unsigned learned_mv, learned_code, active_code;
    uint32_t stable_ms;
    float anchor_ma;
    int eta_minutes;  // Zero when there is insufficient data.
} Analysis;

void update_analysis(Model *m, Sample sample, uint32_t dt);
