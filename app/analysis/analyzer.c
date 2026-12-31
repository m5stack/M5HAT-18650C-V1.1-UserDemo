#include "model/model.h"
#include <math.h>
#include <string.h>

static void append(Model *m, Report r)
{
    Archive *a = &m->archive;
    r.id       = a->count ? a->reports[0].id + 1 : 1;
    r.cell     = a->selected;
    if (a->count < REPORT_COUNT) a->count++;
    memmove(a->reports + 1, a->reports, (a->count - 1) * sizeof(r));
    a->reports[0]   = r;
    m->report_at    = m->now;
    m->save_archive = true;
}

void analyzer_finish(Model *m, RunEnd end)
{
    Analyzer *a = &m->lab;
    Report r    = a->run;
    if (!r.start_v) return;
    r.end = end;
    // Only a continuous full-to-low discharge can update the usable capacity.
    if (a->qualified && end == FINISHED && r.kind == RUN_OUT && r.end_v <= 3.31f && r.mah >= m->capacity * 0.4f &&
        r.mah <= m->capacity * 1.2f && r.ms >= 1800000) {
        Profile *p = &m->archive.cells[m->archive.selected];
        p->learned = p->cycles_learned ? 0.7f * p->learned + 0.3f * r.mah : r.mah;
        if (p->cycles_learned < UINT16_MAX) p->cycles_learned++;
        r.end = LEARNED;
    }
    if (a->manual || r.ms >= 30000 || end == FINISHED) append(m, r);
    if (a->manual || r.end == LEARNED) m->save_record = true;
    if (a->manual) {
        m->event_tone      = end == INTERRUPTED ? TONE_ERROR : TONE_DONE;
        m->motion.activity = m->now;
    }
    a->manual = a->qualified = false;
    a->mah = a->wh = 0;
    a->idle_ms     = 0;
    a->run         = (Report){0};
}

static void start(Model *m, Sample s, bool manual)
{
    Analyzer *a  = &m->lab;
    a->run       = (Report){.kind    = s.ma > 0 ? RUN_OUT : RUN_IN,
                            .start_v = s.volts,
                            .end_v   = s.volts,
                            .peak    = fabsf(s.ma),
                            .cell    = m->archive.selected};
    a->manual    = manual;
    a->qualified = s.ma > 0 && m->gauge.full && m->gauge.percent >= 99.8 && s.volts >= 4.0f;
}

bool test_toggle(Model *m)
{
    if (m->lab.manual) {
        analyzer_finish(m, STOPPED);
        return true;
    }
    if (!m->live.valid || m->status >= LOW_CELL || fabsf(m->live.ma) < 20 || m->pending) return false;
    analyzer_finish(m, AUTOMATIC);
    start(m, m->live, true);
    return true;
}

// Two 300 ms plateaus separated by one conversion. Reject ramps and polarity reversals.
static void estimate_step(Model *m, Sample s)
{
    Analyzer *a = &m->lab;
    Sample *w   = a->window;
    if (a->samples == 7) {
        memmove(w, w + 1, 6 * sizeof(*w));
        a->samples--;
    }
    w[a->samples++] = s;
    if (a->samples < 7) return;
    float di = 0, dv = 0;
    for (int i = 0; i < 3; i++) {
        Sample before = w[i], after = w[4 + i];
        if (fabsf(before.ma - w[0].ma) > 20 || fabsf(after.ma - w[4].ma) > 20 ||
            fabsf(before.volts - w[0].volts) > 0.005f || fabsf(after.volts - w[4].volts) > 0.005f || before.ma < -10 ||
            after.ma < -10)
            return;
        di += after.ma - before.ma;
        dv += before.volts - after.volts;
    }
    if (fabsf(di) < 3 * 200 || fabsf(dv) < 3 * 0.005f) return;
    float resistance = dv * 1e6f / di;
    if (resistance < 5 || resistance > 300) return;
    Profile *p = &m->archive.cells[m->archive.selected];
    if (p->steps >= 5 && p->spread <= 0.15f * p->resistance &&
        fabsf(resistance - p->resistance) > fmaxf(15, 0.5f * p->resistance)) {
        a->samples = 0;
        return;
    }
    float weight     = 1.f / (1 + (p->steps < 7 ? p->steps : 7));
    float difference = p->steps ? resistance - p->resistance : 0;
    p->spread += weight * (fabsf(difference) - p->spread);
    p->resistance = p->steps ? p->resistance + weight * difference : resistance;
    if (p->steps < UINT16_MAX) p->steps++;
    if (p->steps == 1 || p->steps == 5) m->save_archive = true;
    a->samples = 0;
}

void analyzer_sample(Model *m, Sample s, uint32_t dt, float floor_ma)
{
    Analyzer *a = &m->lab;
    if (m->status >= LOW_CELL && a->fault != m->status && (m->now >= 2000 || s.valid)) {
        if (!a->fault_at || m->now - a->fault_at >= 30000 || m->status != a->fault_code) {
            append(m, (Report){.kind         = RUN_FAULT,
                               .status       = m->status,
                               .start_v      = s.volts,
                               .end_v        = s.volts,
                               .peak         = fabsf(s.ma),
                               .charge_fault = m->charge_fault,
                               .boost_fault  = m->boost_fault});
            a->fault_at   = m->now;
            a->fault_code = m->status;
        }
        a->fault = m->status;
    } else if (m->status < LOW_CELL)
        a->fault = IDLE;
    if (!s.valid || m->status >= OVER_CURRENT || m->safety_error || !dt) {
        analyzer_finish(m, INTERRUPTED);
        a->samples = 0;
        return;
    }
    if (m->status < LOW_CELL && !m->pending && !m->charger.enabled && dt >= 75 && dt <= 150)
        estimate_step(m, s);
    else
        a->samples = 0;
    Report *r = &a->run;
    if (r->start_v) {
        Sample prev     = m->live;
        float signed_ma = r->kind == RUN_OUT ? prev.ma : -prev.ma;
        if (signed_ma >= floor_ma) {
            a->mah += signed_ma * dt / 3600000.0;
            a->wh += fabsf(prev.watts) * dt / 3600000.0;
            r->mah  = a->mah;
            r->wh   = a->wh;
            r->peak = fmaxf(r->peak, signed_ma);
        }
        r->ms += dt;
        r->end_v   = s.volts;
        float flow = r->kind == RUN_OUT ? s.ma : -s.ma;
        a->idle_ms = flow < floor_ma ? a->idle_ms + dt : 0;
        if (flow <= -floor_ma || dt > 150 || m->charge_state == 1 || m->pending) a->qualified = false;
        bool done = r->kind == RUN_IN && m->analysis.phase == PHASE_DONE;
        bool low  = r->kind == RUN_OUT && m->status == LOW_CELL;
        if (low && (flow < 0 || s.volts < 3.15f || s.volts > 3.31f || prev.volts > 3.36f)) a->qualified = false;
        if (done || low)
            analyzer_finish(m, FINISHED);
        else if (flow <= -20 || a->idle_ms >= 30000 || r->ms >= 86400000)
            analyzer_finish(m, a->manual ? INTERRUPTED : AUTOMATIC);
    }
    if (!r->start_v && fabsf(s.ma) >= 20 && (m->status < LOW_CELL || s.ma < 0) &&
        !(s.ma < 0 && m->analysis.phase == PHASE_DONE))
        start(m, s, false);
}
