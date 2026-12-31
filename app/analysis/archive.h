#pragma once

#include "model/types.h"
#include "model/gauge.h"
#include "model/preferences.h"

#define PROFILES     3
#define REPORT_COUNT 32
typedef enum { RUN_IN, RUN_OUT, RUN_FAULT } RunKind;
typedef enum { AUTOMATIC, STOPPED, FINISHED, INTERRUPTED, LEARNED } RunEnd;
typedef struct {
    uint32_t id, ms;
    float mah, wh, peak, start_v, end_v;
    uint8_t kind, end, cell, status, charge_fault, boost_fault;
} Report;

typedef struct {
    BatteryRecord battery;
    double wh[2];
    float learned, resistance, spread, manual_r;
    uint16_t capacity, steps, cycles_learned;
    bool manual_valid;
} Profile;

typedef struct {
    Profile cells[PROFILES];
    Report reports[REPORT_COUNT];  // Newest first, across profiles.
    uint8_t selected, count;
} Archive;

void archive_init(Model *m);
bool archive_load(Model *m, const Archive *archive);
void archive_sync(Model *m);
bool reset_allowed(const Model *m, SystemItem item);
void archive_prepare_reset(const Model *m, SystemItem item, Archive *next);
void archive_apply_reset(Model *m, SystemItem item, const Archive *next);
float usable_capacity(const Model *m);
bool profile_next(Model *m);
void profile_capacity(Model *m, unsigned capacity);
const Report *report_find(const Model *m, unsigned index, int kind);
float report_mean(const Report *r);
