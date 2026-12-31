#include "model/model.h"
#include "model/measurement.h"
#include <math.h>
#include <string.h>

void integrate_sample(Model *m, uint32_t now)
{
    double hours   = (now - m->last_sample) / 3600000.0;
    m->last_sample = now;
    if (!m->live.valid || fabsf(m->live.ma) < current_floor(m) || hours > 350 / 3600000.0) return;
    const int out = m->live.ma > 0;
    double delta  = m->live.ma * hours;
    m->totals.mah[out] += fabs(delta);
    m->record.mah[out] += fabs(delta);
    m->archive.cells[m->archive.selected].wh[out] += fabs(m->live.watts) * hours;
    m->totals.wh[out] += fabs(m->live.watts) * hours;
    m->gauge.percent -= 100 * delta / usable_capacity(m);
}

void model_measure(Model *m, uint32_t now, Sample sample, Status status)
{
    m->now = now;
    if (sample.valid && (!isfinite(sample.volts) || !isfinite(sample.ma) || sample.volts < 0 || sample.volts > 41 ||
                         fabsf(sample.ma) > 8192)) {
        status = LOST;
        sample = (Sample){0};
    }
    if (!sample.valid) {
        sample = (Sample){0};
        if (status < LOW_CELL) status = LOST;
    }
    m->raw = sample;
    if (m->boost_fault || (m->charge_fault && m->charge_fault != 2 && m->charge_fault != 3))
        m->last_fault = (m->boost_fault << 3) | m->charge_fault;
    calibration_sample(m, now, sample);
    if (sample.valid) {
        sample.volts *= m->calibration.voltage_gain;
        sample.ma    = (sample.ma - m->calibration.zero_ma) * m->calibration.current_gain;
        sample.watts = sample.volts * sample.ma * 0.001f;
    }
    uint32_t elapsed = now - m->last_sample;
    if (!sample.valid || !m->live.valid || elapsed > 350) {
        elapsed        = 0;
        m->last_sample = now;
    }
    integrate_sample(m, now);
    status = update_gauge(m, sample, status, elapsed);
    if (status >= LOW_CELL && m->status != status) m->alarm = true;
    m->status = status;
    update_analysis(m, sample, elapsed);
    analyzer_sample(m, sample, elapsed, current_floor(m));
    power_events(m);
    gauge_checkpoint(m, now);
    // Smooth readouts only. Preserve calibrated peaks, integration and protection inputs.
    Sample *display = &m->filtered;
    if (!elapsed || !display->valid || status >= LOW_CELL)
        *display = sample;
    else {
        float delta = fabsf(display->ma - sample.ma);
        float tau   = delta > 30 || fabsf(display->volts - sample.volts) > 0.015f ? 40.f : 350.f;
        float blend = elapsed / (elapsed + tau);
        display->volts += blend * (sample.volts - display->volts);
        display->ma += blend * (sample.ma - display->ma);
    }
    if (fabsf(sample.ma) < current_floor(m) && (status == IDLE || status == COMPLETE || status == LIMIT_REACHED))
        display->ma = 0;
    display->watts = display->volts * display->ma * 0.001f;
    m->live        = sample;
    if (sample.valid && sample.ma >= current_floor(m)) m->totals.peak = fmaxf(m->totals.peak, sample.ma);
    history_push(m, sample, now);
}
