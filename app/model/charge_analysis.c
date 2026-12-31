#include "model/model.h"
#include <math.h>

// Net cell current includes the load. CC and CV are estimates, only Done is a chip flag.
static void update_eta(Model *m, Sample s, uint32_t dt)
{
    Analysis *a    = &m->analysis;
    a->eta_minutes = 0;
    bool charging  = a->phase == PHASE_CC || a->phase == PHASE_CV;
    if (!dt || !s.valid || m->pending || m->status >= LOW_CELL || fabsf(s.ma) < 5 ||
        (charging && (s.ma >= 0 || m->dpm)) || (!charging && s.ma <= 0)) {
        a->flow_ms = a->trend_ms = 0;
        a->taper_minutes         = 0;
        return;
    }
    if (!a->flow_ms || a->fast_ma * s.ma < 0) {
        a->flow_ms = a->trend_ms = 0;
        a->fast_ma = a->slow_ma = a->anchor_ma = s.ma;
        a->stable_ms                           = 0;
        a->taper_minutes                       = 0;
    }
    // Ignore short pulses in the long average, but follow a new plateau after 8 s.
    if (fabsf(s.ma - a->anchor_ma) > fmaxf(10, 0.08f * fabsf(a->anchor_ma))) {
        a->stable_ms = 0;
        a->anchor_ma = s.ma;
    } else if (a->stable_ms < 8000)
        a->stable_ms += dt;
    a->fast_ma += (s.ma - a->fast_ma) * dt / 5000.f;
    float time_ms = !charging && a->stable_ms >= 8000 ? 5000.f : 60000.f;
    a->slow_ma += (s.ma - a->slow_ma) * dt / time_ms;
    if (a->flow_ms < 60000) a->flow_ms += dt;
    if (a->flow_ms < 5000) return;
    // Track sustained load changes sooner while damping short current spikes.
    float divergence = fabsf(a->fast_ma - a->slow_ma) / fmaxf(50, fabsf(a->slow_ma));
    float weight     = 0.35f + 0.40f * fminf(1, divergence);
    float rate       = fabsf(a->slow_ma + weight * (a->fast_ma - a->slow_ma));
    float remaining  = m->soc;
    if (charging) {
        bool learned = a->learned_mv == m->charger.voltage_mv && a->learned_code == m->charger.current_code;
        float limit  = voltage_percent(m->charger.voltage_mv * 0.001f);
        remaining    = limit - m->soc;
        if (a->phase == PHASE_CV) {
            // Fit an exponential taper over 30 s. The 136 mA termination is on R7,
            // so don't extrapolate from a near-zero or non-declining net current.
            float current = -a->fast_ma;
            if (!a->trend_ms) a->trend_start = current;
            a->trend_ms += dt;
            if (a->trend_ms >= 30000) {
                float ratio      = current / a->trend_start;
                a->taper_minutes = 0;
                if (ratio > 0.75f && ratio < 0.998f && current > 136)
                    a->taper_minutes = (a->trend_ms / 60000.f) * logf(current / 136.f) / -logf(ratio);
                a->trend_ms = 0;
            } else if (a->taper_minutes > 0)
                a->taper_minutes -= dt / 60000.f;
            if (current > 136 && a->taper_minutes > 0 && a->taper_minutes <= 180) {
                float minutes = a->taper_minutes;
                if (learned && a->learned_cv_ms > a->active.cv_ms) {
                    float history = (a->learned_cv_ms - a->active.cv_ms) / 60000.f;
                    if (fabsf(history - minutes) < minutes * 0.5f) minutes += (history - minutes) * 0.25f;
                }
                a->eta_minutes = (int)ceilf(minutes);
            }
            return;
        }
    }
    if (remaining > 0) a->eta_minutes = (int)ceilf(0.6f * usable_capacity(m) * remaining / rate);
}

void update_analysis(Model *m, Sample s, uint32_t dt)
{
    Analysis *a        = &m->analysis;
    ChargeReport *run  = &a->active;
    ChargeReport *last = &m->record.report;
    bool available = s.valid && m->charger_online && !m->charger.otg && !m->charge_fault && m->status < OVER_CURRENT;
    bool enabled   = available && m->charger.enabled && !m->cd && !m->pending;
    bool running   = enabled && m->charge_state == 1;
    bool done      = enabled && m->charge_state == 2;
    if (!dt || dt > 150 || !enabled || m->dpm || a->active_code != m->charger.current_code || (running && s.ma > 0))
        a->continuous_cv = false;
    if (!available || !dt) {
        a->settling = false;
        a->rest_ms  = 0;
        if (!s.valid || m->charger.otg || m->status >= OVER_CURRENT) a->waiting_rest = false;
    }
    if (!m->charger_online && a->offline_ms < 5000) a->offline_ms += dt;
    if (m->charger_online) a->offline_ms = 0;
    if ((!s.valid || !m->charger_online) && m->gauge.initialized && a->offline_ms < 5000) {
        a->phase       = PHASE_NONE;
        a->eta_minutes = 0;
        a->flow_ms = a->near_ms = a->trend_ms = 0;
        return;
    }
    bool continuous = dt && a->phase != PHASE_NONE && run->before.valid && run->target_mv == m->charger.voltage_mv;
    if (continuous && (running || done)) {
        run->elapsed_ms += dt;
        if (run->before.ma <= -current_floor(m)) run->mah -= run->before.ma * dt / 3600000.0;
        if (a->phase == PHASE_CV) run->cv_ms += dt;
    }
    if (running) {
        if (run->target_mv != m->charger.voltage_mv || a->active_code != m->charger.current_code) {
            a->active_code   = m->charger.current_code;
            a->continuous_cv = false;
            a->flow_ms       = 0;
            *run             = (ChargeReport){.target_mv = m->charger.voltage_mv};
            a->near_ms = a->trend_ms = 0;
            a->phase                 = PHASE_CC;
        } else if (a->phase == PHASE_NONE) {
            a->phase = PHASE_CC;
        }
        a->settling = a->waiting_rest = false;
        float margin                  = run->target_mv - 1000 * s.volts;
        if (m->dpm || margin > 60) {
            a->phase         = PHASE_CC;
            a->continuous_cv = false;
            a->near_ms = a->trend_ms = 0;
            a->taper_minutes         = 0;
        } else if (a->phase != PHASE_CV) {
            if (margin <= 25 && -s.ma < 0.95f * charge_ma(&m->charger))
                a->near_ms += dt;
            else
                a->near_ms = 0;
            if (a->near_ms >= 3000) {
                a->continuous_cv = run->elapsed_ms >= 60000 && !run->cv_ms;
                a->phase         = PHASE_CV;
                a->flow_ms       = 0;
            }
        }
        run->before = s;
    } else {
        if (done && continuous) {
            if (a->continuous_cv && run->cv_ms >= 60000 && run->cv_ms <= 10800000 &&
                run->before.volts * 1000 >= run->target_mv - 40 && run->before.ma < 0) {
                bool same        = a->learned_mv == run->target_mv && a->learned_code == a->active_code;
                a->learned_cv_ms = same ? (3 * a->learned_cv_ms + run->cv_ms) / 4 : run->cv_ms;
                a->learned_mv    = run->target_mv;
                a->learned_code  = a->active_code;
            }
            *last       = *run;
            a->after_ms = a->rest_ms = 0;
            a->settling = a->waiting_rest = true;
            m->save_record                = true;
        } else if (a->settling) {
            a->after_ms += dt;
            if (a->after_ms >= 1000) {
                last->after    = s;
                a->settling    = false;
                m->save_record = true;
            }
        }
        if (a->waiting_rest && !a->settling && fabsf(s.ma) > 10) a->waiting_rest = false;
        if (a->waiting_rest) {
            if (available && fabsf(s.ma) < current_floor(m))
                a->rest_ms += dt;
            else
                a->rest_ms = 0;
            if (a->rest_ms >= 1800000) {
                last->rested_v  = s.volts;
                a->waiting_rest = false;
                m->save_record  = true;
            }
        }
        *run     = (ChargeReport){0};
        a->phase = done ? PHASE_DONE : PHASE_NONE;
    }
    update_eta(m, s, dt);
}
