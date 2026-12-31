#pragma once

#include "model/types.h"

typedef struct {
    float zero_ma, voltage_gain, current_gain, resistance_mohm;
    float noise_ma;
    uint32_t measured;  // Bit per calibrated channel, including a measured zero offset of 0.
} Calibration;

typedef enum { CAL_ZERO, CAL_VOLTAGE, CAL_CURRENT, CAL_RESISTANCE, CAL_RESET, CAL_BACK } CalItem;
typedef enum { CAL_IDLE, CAL_SAMPLING, CAL_WRITE, CAL_SAVED, CAL_UNSTABLE, CAL_RANGE, CAL_FAILED } CalState;
typedef struct {
    CalState state;
    CalItem item;
    int reference;
    uint32_t started;
    int count;
    float sum, minimum, maximum;
    Calibration candidate;
} CalibrationRun;

bool calibration_valid(Calibration cal);
void calibration_migrate(Calibration *cal);
void calibration_begin(Model *m, CalItem item, int reference);
void calibration_finish(Model *m, bool saved);
void calibration_sample(Model *m, uint32_t now, Sample raw);
extern const Calibration calibration_defaults;
