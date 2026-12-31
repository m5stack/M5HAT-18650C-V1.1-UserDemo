#include "model/model.h"
#include <math.h>
#include <string.h>

static Profile *current(Model *m)
{
    return &m->archive.cells[m->archive.selected];
}

void archive_sync(Model *m)
{
    Profile *p      = current(m);
    p->battery      = m->record;
    p->capacity     = (uint16_t)m->capacity;
    p->manual_r     = m->calibration.resistance_mohm;
    p->manual_valid = m->calibration.measured & (1u << CAL_RESISTANCE);
}

float usable_capacity(const Model *m)
{
    const Profile *p = &m->archive.cells[m->archive.selected];
    // Require two complete runs before adapting the gauge. Keep rated capacity for SOH.
    if (p->cycles_learned >= 2 && p->learned >= 0.4f * m->capacity && p->learned <= 1.2f * m->capacity)
        return p->learned;
    return m->capacity;
}

void archive_init(Model *m)
{
    m->archive = (Archive){0};
    for (int i = 0; i < PROFILES; i++) m->archive.cells[i].capacity = 2200;
    archive_sync(m);
}

static void activate(Model *m)
{
    const Profile *p               = current(m);
    m->capacity                    = p->capacity;
    m->calibration.resistance_mohm = p->manual_r;
    m->calibration.measured &= ~(1u << CAL_RESISTANCE);
    if (p->manual_valid) m->calibration.measured |= 1u << CAL_RESISTANCE;
    m->lab              = (Analyzer){0};
    m->analysis         = (Analysis){0};
    m->report_at        = 0;
    m->completed_charge = m->restored = m->restore = false;
    m->record                                      = (BatteryRecord){0};
    m->gauge                                       = (Gauge){0};
    m->live.valid                                  = false;
    model_restore(m, &p->battery);
    m->gauge.last_valid = m->now;
}

bool archive_load(Model *m, const Archive *archive)
{
    if (archive->selected >= PROFILES || archive->count > REPORT_COUNT) return false;
    for (int i = 0; i < PROFILES; i++) {
        const Profile *p = &archive->cells[i];
        if (!battery_valid(&p->battery) || !isfinite(p->wh[0]) || !isfinite(p->wh[1]) || p->wh[0] < 0 || p->wh[1] < 0 ||
            !(p->spread >= 0 && p->spread <= 300) || p->capacity < 1000 || p->capacity > 4000 || p->capacity % 100 ||
            !(p->manual_r >= 0 && p->manual_r <= 300) || !(p->learned >= 0 && p->learned <= 4800) ||
            !(p->resistance >= 0 && p->resistance <= 300))
            return false;
    }
    for (unsigned i = 0; i < archive->count; i++) {
        const Report *r = &archive->reports[i];
        if (!isfinite(r->mah) || !isfinite(r->wh) || !isfinite(r->peak) || !isfinite(r->start_v) ||
            !isfinite(r->end_v) || r->mah < 0 || r->wh < 0 || r->peak < 0 || r->kind > RUN_FAULT ||
            r->cell >= PROFILES || r->end > LEARNED || r->status > NO_CELL || r->boost_fault > 7 || r->charge_fault > 7)
            return false;
    }
    m->archive = *archive;
    activate(m);
    return true;
}

bool reset_allowed(const Model *m, SystemItem item)
{
    if (m->pending || m->charger.enabled || m->charger.otg || m->lab.manual) return false;
    if (item == SYS_CELL && m->live.valid && fabsf(m->live.ma) >= 10) return false;
    return item >= SYS_HISTORY && item <= SYS_FACTORY;
}

// Persist the proposed archive before publishing a destructive action to the UI.
void archive_prepare_reset(const Model *m, SystemItem item, Archive *next)
{
    *next = m->archive;
    if (item == SYS_HISTORY) {
        next->count = 0;
        memset(next->reports, 0, sizeof(next->reports));
    } else if (item == SYS_CELL) {
        next->cells[next->selected] = (Profile){.capacity = 2200};
        unsigned kept               = 0;
        for (unsigned i = 0; i < next->count; i++) {
            if (next->reports[i].cell != next->selected) next->reports[kept++] = next->reports[i];
        }
        memset(next->reports + kept, 0, (REPORT_COUNT - kept) * sizeof(Report));
        next->count = kept;
    }
}

void archive_apply_reset(Model *m, SystemItem item, const Archive *next)
{
    m->archive   = *next;
    m->report_at = 0;
    if (item == SYS_CELL) {
        activate(m);
        model_clear(m);
        m->save_prefs = true;
    }
}

const Report *report_find(const Model *m, unsigned index, int kind)
{
    for (unsigned i = 0; i < m->archive.count; i++) {
        const Report *r = &m->archive.reports[i];
        if (r->cell != m->archive.selected || (kind >= 0 && r->kind != kind)) continue;
        if (!index--) return r;
    }
    return NULL;
}

float report_mean(const Report *r)
{
    return r->ms ? r->mah * 3600000.f / r->ms : 0;
}

bool profile_next(Model *m)
{
    if (m->charger.enabled || m->charger.otg || m->pending || m->lab.manual ||
        (m->live.valid && fabsf(m->live.ma) >= 10))
        return false;
    analyzer_finish(m, AUTOMATIC);
    archive_sync(m);
    m->archive.selected = (m->archive.selected + 1) % PROFILES;
    activate(m);
    model_clear(m);
    m->save_record = m->save_archive = true;
    return true;
}

void profile_capacity(Model *m, unsigned capacity)
{
    if (capacity == m->capacity || capacity < 1000 || capacity > 4000 || capacity % 100) return;
    m->capacity               = capacity;
    m->analysis.learned_cv_ms = m->analysis.learned_mv = 0;
    Profile *profile                                   = &m->archive.cells[m->archive.selected];
    profile->learned                                   = 0;
    profile->cycles_learned                            = 0;
    m->lab.qualified                                   = false;
    m->save_archive = m->save_record = m->save_prefs = true;
}
