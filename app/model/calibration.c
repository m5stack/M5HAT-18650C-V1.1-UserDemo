#include "model/model.h"
#include <math.h>
#include <string.h>

const Calibration calibration_defaults = {.voltage_gain = 1, .current_gain = 1};

bool calibration_valid(Calibration c)
{
    return fabsf(c.zero_ma) <= 10 && c.voltage_gain >= 0.98f && c.voltage_gain <= 1.02f && c.current_gain >= 0.90f &&
           c.current_gain <= 1.10f && c.resistance_mohm >= 0 && c.resistance_mohm <= 300 && c.noise_ma >= 0 &&
           c.noise_ma <= 2 && c.measured < (1u << CAL_RESET);
}

void calibration_migrate(Calibration *c)
{
    if (c->zero_ma != 0) c->measured |= 1u << CAL_ZERO;
    if (c->voltage_gain != 1) c->measured |= 1u << CAL_VOLTAGE;
    if (c->current_gain != 1) c->measured |= 1u << CAL_CURRENT;
    if (c->resistance_mohm != 0) c->measured |= 1u << CAL_RESISTANCE;
}

void calibration_begin(Model *m, CalItem item, int reference)
{
    CalibrationRun *run = &m->calibration_run;
    *run                = (CalibrationRun){
                       .item = item, .reference = reference, .started = m->now, .state = CAL_SAMPLING, .candidate = m->calibration};
    if (m->lab.manual || m->pending || m->charger.enabled || m->charger.otg) {
        run->state = CAL_UNSTABLE;
    } else if (item == CAL_RESET) {
        run->candidate = calibration_defaults;
        run->state     = CAL_WRITE;
    } else if (item == CAL_RESISTANCE) {
        run->candidate.resistance_mohm = reference;
        run->candidate.measured |= 1u << item;
        run->state = calibration_valid(run->candidate) ? CAL_WRITE : CAL_RANGE;
    }
}

void calibration_sample(Model *m, uint32_t now, Sample raw)
{
    CalibrationRun *run = &m->calibration_run;
    if (run->state != CAL_SAMPLING) return;
    if ((int32_t)(now - run->started) < 0) return;
    if (!raw.valid || now - run->started > 3500 || now - m->last_sample > 350 || !m->charger_online || m->pending ||
        m->charger.enabled || m->charger.otg || m->charge_state == 1 || raw.volts < 3 || raw.volts > 4.25f ||
        fabsf(raw.ma) > 2000) {
        run->state = CAL_UNSTABLE;
        return;
    }
    // Measure raw data, never compound a previous gain correction.
    float v = run->item == CAL_VOLTAGE ? raw.volts * 1000 : raw.ma;
    if (!run->count) run->minimum = run->maximum = v;
    run->minimum = fminf(run->minimum, v);
    run->maximum = fmaxf(run->maximum, v);
    run->sum += v;
    if (++run->count < 20) return;
    float mean      = run->sum / run->count;
    float tolerance = run->item == CAL_ZERO ? 2.f : 5.f;
    if (run->maximum - run->minimum > tolerance) {
        run->state = CAL_UNSTABLE;
        return;
    }
    Calibration *c = &run->candidate;
    c->measured |= 1u << run->item;
    if (run->item == CAL_ZERO) {
        c->zero_ma  = mean;
        c->noise_ma = fmaxf(mean - run->minimum, run->maximum - mean);
    } else if (run->item == CAL_VOLTAGE)
        c->voltage_gain = run->reference / mean;
    else {
        float load = mean - c->zero_ma;
        if (load < 90 || run->reference < 100) {
            run->state = CAL_RANGE;
            return;
        }
        c->current_gain = run->reference / load;
    }
    run->state = calibration_valid(*c) ? CAL_WRITE : CAL_RANGE;
}

void calibration_finish(Model *m, bool saved)
{
    CalibrationRun *run = &m->calibration_run;
    if (run->state != CAL_WRITE) return;
    run->state    = saved ? CAL_SAVED : CAL_FAILED;
    m->event_tone = saved ? TONE_SAVED : TONE_ERROR;
    if (saved) {
        if (m->lab.manual) test_toggle(m);
        m->lab         = (Analyzer){0};
        m->calibration = run->candidate;
        m->gauge       = (Gauge){0};
        m->analysis    = (Analysis){0};
        m->restore = m->restored = false;
        m->record.ocv            = 0;
        m->save_record           = true;
        m->live.valid            = false;
        memset(m->traces, 0, sizeof(m->traces));
    }
}
