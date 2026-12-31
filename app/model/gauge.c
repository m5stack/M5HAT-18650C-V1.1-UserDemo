#include "model/model.h"
#include <math.h>
#include <string.h>

float voltage_percent(float volts)
{
    static const float curve[] = {3.2f, 3.55f, 3.65f, 3.70f, 3.74f, 3.78f, 3.82f, 3.87f, 3.94f, 4.05f, 4.2f};
    if (volts <= curve[0]) return 0;
    for (int i = 1; i <= 10; ++i) {
        if (volts <= curve[i]) return 10 * (i - 1 + (volts - curve[i - 1]) / (curve[i] - curve[i - 1]));
    }
    return 100;
}

// StickS3 U15 exposes CHRG to PM1 G0. Its DONE pin is unconnected.
// Require a continuous, powered charge-to-idle transition near the top of charge.
void host_measure(Model *m, uint32_t now, float volts, bool charging, bool supplied, bool enabled)
{
    HostGauge *g      = &m->host;
    uint32_t dt       = now - g->last_ms;
    bool was_charging = m->host_charging;
    bool was_high     = m->host_volts >= 4.16f && m->host_volts <= 4.25f;
    // HAT2_5VIN bypasses the input ADC. Require sustained cell discharge
    // and a CHRG transition on that same path, with OTG and charging off.
    bool inferred = !supplied && m->charger_online && !m->pending && !m->charger.otg && !m->charger.enabled &&
                    m->live.valid && m->live.ma >= 20 && m->status == DISCHARGE && now - m->last_sample <= 350;
    if (dt > 350 || g->supplied != supplied || g->inferred != inferred || !g->enabled) {
        *g = (HostGauge){0};
        dt = 0;
    }
    g->last_ms  = now;
    g->supplied = supplied;
    g->inferred = inferred;
    g->enabled  = enabled;
    if (!isfinite(volts)) volts = 0;
    m->host_volts    = volts;
    m->host_charging = volts > 0 && charging;
    if ((!supplied && !inferred) || !enabled || !isfinite(volts) || volts < 4.10f || volts > 4.25f) {
        g->charging_ms = g->stopped_ms = 0;
        g->full                        = false;
    } else if (charging) {
        g->full       = false;
        g->stopped_ms = 0;
        if (volts < 4.16f || !was_charging || !was_high)
            g->charging_ms = 0;
        else if (g->charging_ms < (inferred ? 15000u : 2000u))
            g->charging_ms += dt;
    } else if (!g->full) {
        if (volts < 4.12f || g->charging_ms < (inferred ? 15000u : 2000u)) {
            g->charging_ms = g->stopped_ms = 0;
        } else {
            if (was_charging)
                g->stopped_ms = 0;
            else
                g->stopped_ms += dt;
            g->full = g->stopped_ms >= (inferred ? 30000u : 5000u);
        }
    }
    m->host_soc = g->full ? 100 : fminf(99, voltage_percent(volts));
}

float current_floor(const Model *m)
{
    const Calibration *c = &m->calibration;
    if (!(c->measured & (1u << CAL_ZERO))) return 5;
    return (c->noise_ma + 0.25f) * c->current_gain;
}

bool battery_valid(const BatteryRecord *r)
{
    const ChargeReport *report = &r->report;
    return isfinite(r->mah[0]) && isfinite(r->mah[1]) && r->mah[0] >= 0 && r->mah[1] >= 0 && r->full <= 1 &&
           r->percent >= 0 && r->percent <= 100 && isfinite(r->ocv) && isfinite(r->capacity) && isfinite(report->mah) &&
           report->mah >= 0 && isfinite(report->rested_v) && isfinite(report->before.volts) &&
           isfinite(report->after.volts) && isfinite(report->before.ma) && isfinite(report->after.ma) &&
           report->cv_ms <= report->elapsed_ms && (!report->target_mv || charger_limits_valid(0, report->target_mv));
}

void model_restore(Model *m, const BatteryRecord *record)
{
    if (!battery_valid(record)) return;
    m->record  = *record;
    m->restore = record->ocv >= 2.5f && record->ocv <= 4.30f && record->capacity == m->capacity &&
                 !memcmp(&record->calibration, &m->calibration, sizeof(Calibration));
    m->gauge      = (Gauge){0};
    m->live.valid = false;
}

void gauge_checkpoint(Model *m, uint32_t now)
{
    BatteryRecord *record = &m->record;
    Gauge *g              = &m->gauge;
    if (!g->initialized) return;
    uint32_t age = now - m->last_save;
    if (!m->save_record && record->ocv && record->full == g->full && record->capacity == m->capacity && age < 900000 &&
        (age < 60000 || fabs(g->percent - record->percent) < (g->full ? 0.25 : 1)))
        return;
    record->percent     = g->percent;
    record->full        = g->full;
    record->ocv         = g->ocv;
    record->capacity    = m->capacity;
    record->calibration = m->calibration;
    m->last_save        = now;
    m->save_record      = true;
}

Status update_gauge(Model *m, Sample s, Status status, uint32_t elapsed)
{
    Gauge *g = &m->gauge;
    if (!s.valid) {
        g->done_ms = g->low_ms = g->rest_ms = 0;
        if (status == NO_CELL || ((g->initialized || m->restore) && m->now - g->last_valid > 5000)) {
            *g         = (Gauge){0};
            m->restore = m->restored = false;
            if (m->record.ocv) {
                m->record.ocv  = 0;
                m->save_record = true;
            }
        }
        return status;
    }
    // Positive current is discharge. Only the SOC estimate uses compensated voltage.
    const Profile *profile = &m->archive.cells[m->archive.selected];
    float resistance       = m->calibration.resistance_mohm;
    if (!(m->calibration.measured & (1u << CAL_RESISTANCE)) && !resistance && profile->steps >= 5 &&
        profile->spread <= 0.15f * profile->resistance)
        resistance = profile->resistance;
    float ocv      = s.volts + s.ma * resistance * 1e-6f;
    float estimate = voltage_percent(ocv);
    if (!g->initialized || (!elapsed && (m->now - g->last_valid > 5000 || fabsf(g->ocv - ocv) > 0.12f))) {
        *g                     = (Gauge){0};
        g->initialized         = true;
        const BatteryRecord *r = &m->record;
        m->restored            = m->restore && fabsf(r->ocv - ocv) <= 0.08f && (!r->full || ocv >= 4.10f);
        g->percent             = m->restored ? r->percent : estimate;
        g->full                = m->restored && r->full;
        m->restore             = false;
        if (!m->restored) m->save_record = true;
    }
    g->last_valid = m->now;
    g->ocv        = ocv;
    bool done     = m->charger_online && m->charger.enabled && !m->charger.otg && !m->pending && m->charge_state == 2 &&
                !m->charge_fault && status < LOW_CELL;
    // STAT can stay at Done while the system draws current from the cell.
    // Anchor once per charge cycle so a continuing discharge still consumes SOC.
    if (m->charger_online && (m->charge_state == 1 || !m->charger.enabled)) g->done_latched = false;
    bool near_full = done && !g->done_latched && m->charger.voltage_mv == 4200 && s.volts >= 4.15f &&
                     s.volts <= 4.25f && s.ma >= -10;
    if (!elapsed || !near_full)
        g->done_ms = 0;
    else if (g->done_ms < 2000)
        g->done_ms += elapsed;
    if (g->done_ms >= 2000) {
        g->done_latched = true;
        g->full         = true;
        g->percent      = 100;
    }
    if (ocv < 4.10f && elapsed) {
        if (g->low_ms < 10000) g->low_ms += elapsed;
    } else
        g->low_ms = 0;
    if (g->full &&
        (g->percent <= 99 || g->low_ms >= 10000 || status == LOW_CELL || (done && m->charger.voltage_mv < 4200))) {
        g->full    = false;
        g->percent = fmin(g->percent, 99);
    }

    // Anchor to the voltage curve only after sustained rest. Under load use coulomb counting.
    if (fabsf(s.ma) >= current_floor(m) || !elapsed || m->charge_state == 1)
        g->rest_ms = 0;
    else if (g->rest_ms < 30000)
        g->rest_ms += elapsed;
    if (!g->full && g->rest_ms >= 30000) g->percent += (estimate - g->percent) * elapsed / 120000.0;
    g->percent = fmin(100, fmax(0, g->percent));
    m->soc     = g->full ? 100 : fmin(99, g->percent);
    if (status >= LOW_CELL || status == OTG_OUT) return status;
    if (done && m->charger.voltage_mv < 4200) return LIMIT_REACHED;
    if (g->full && fabsf(s.ma) < current_floor(m) && m->charge_state != 1 && !m->charge_fault) return COMPLETE;
    float threshold = current_floor(m);
    if (m->status == IDLE) threshold += 0.5f;
    if (fabsf(s.ma) < threshold) return IDLE;
    return s.ma > 0 ? DISCHARGE : CHARGE;
}
