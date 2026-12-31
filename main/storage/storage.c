#include "storage/storage.h"
#include "storage/preferences.h"
#include "storage/history.h"
#include "model/model.h"
#include "esp_system.h"

static void management_tick(Model *m)
{
    if (m->operation != OP_PENDING) return;
    bool ok = false;
    if (reset_allowed(m, m->request)) {
        if (m->request == SYS_FACTORY) {
            if (factory_reset(true)) esp_restart();
        } else if (m->request == SYS_CAL) {
            calibration_begin(m, CAL_RESET, 0);
            save_calibration(m);
            ok                       = m->calibration_run.state == CAL_SAVED;
            m->calibration_run.state = CAL_IDLE;
        } else {
            ok = history_reset(m);
        }
    }
    m->operation  = ok ? OP_OK : OP_ERROR;
    m->event_tone = ok ? TONE_SAVED : TONE_ERROR;
}

void storage_init(Model *m)
{
    load_preferences(m);
    load_archive(m);
}

void storage_tick(Model *m)
{
    management_tick(m);
    if (m->save_prefs) save_preferences(m);
    if (m->calibration_run.state == CAL_WRITE) save_calibration(m);
    save_battery(m);
}
