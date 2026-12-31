#pragma once

#include "model/types.h"
#include "model/calibration.h"
#include "model/charge_analysis.h"

typedef struct {
    double percent;
    uint32_t done_ms, low_ms, rest_ms, last_valid;
    float ocv;
    bool initialized, full, done_latched;
} Gauge;

typedef struct {
    uint32_t last_ms, charging_ms, stopped_ms;
    bool supplied, enabled, full, inferred;
} HostGauge;

typedef struct {
    float percent, ocv, capacity;
    uint32_t full;
    Calibration calibration;
    double mah[2];
    ChargeReport report;
} BatteryRecord;

float voltage_percent(float volts);
void host_measure(Model *m, uint32_t now, float volts, bool charging, bool supplied, bool enabled);
bool battery_valid(const BatteryRecord *record);
void model_restore(Model *m, const BatteryRecord *record);
float current_floor(const Model *m);
void gauge_checkpoint(Model *m, uint32_t now);
Status update_gauge(Model *m, Sample sample, Status status, uint32_t elapsed);
