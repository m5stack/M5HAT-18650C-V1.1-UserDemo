#pragma once

#include "model/types.h"
#include "analysis/archive.h"

typedef struct {
    Report run;
    double mah, wh;
    bool manual, qualified;
    uint32_t idle_ms, fault_at;
    Status fault, fault_code;
    Sample window[7];
    unsigned samples;
} Analyzer;

void analyzer_sample(Model *m, Sample sample, uint32_t dt, float floor_ma);
bool test_toggle(Model *m);
void analyzer_finish(Model *m, RunEnd end);
