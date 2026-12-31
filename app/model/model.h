#pragma once

#include "analysis/analyzer.h"
#include "audio/feedback.h"
#include "model/measurement.h"
#include "model/motion.h"
#include "model/trace.h"

typedef struct {
    double mah[2], wh[2];  // 0 = in, 1 = out
    float peak;
    uint32_t seconds;
} Totals;

struct Model {
    uint32_t now, last_sample, reset_at, last_tick, session_ms;
    Status status;
    bool usb, alarm, hardware, host_charging, charger_online, pending, starting_otg;
    uint8_t charge_fault, boost_fault, charge_state, safety, last_fault;
    bool cd, dpm, safety_error;
    PowerResult result;
    uint32_t result_at;
    uint8_t result_boost_fault;
    Sample raw, live, filtered;
    Trace traces[WINDOWS];
    Calibration calibration;
    CalibrationRun calibration_run;
    Gauge gauge;
    HostGauge host;
    Analysis analysis;
    BatteryRecord record;
    Archive archive;
    Analyzer lab;
    bool save_archive, storage_error;
    bool first_use, ina_ok, imu_ok, audio_ok, settings_error;
    Operation operation;
    SystemItem request;
    const char *version;
    const char *idf_version;
    uint32_t report_at;
    bool restore, restored, save_record;
    uint32_t last_save;
    float soc, host_soc, host_volts, capacity;
    Totals totals;
    Preferences prefs;
    Charger charger;
    Motion motion;
    bool portrait, save_prefs, animate;
    Tone key_tone, event_tone;
    bool input_known, input_present, input_candidate, completed_charge;
    uint32_t input_since, completed_at, last_alarm;
    Preset requested_preset;
    float brightness;
};

void model_init(Model *m);
void model_tick(Model *m, uint32_t now);
void model_clear(Model *m);
