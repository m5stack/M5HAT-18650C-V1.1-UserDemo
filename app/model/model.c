#include "model/model.h"
#include "model/measurement.h"
#include <string.h>

void model_tick(Model *m, uint32_t now)
{
    m->now = now;
    m->session_ms += now - m->last_tick;
    m->last_tick = now;
    m->totals.seconds += m->session_ms / 1000;
    m->session_ms %= 1000;
}

void model_clear(Model *m)
{
    m->totals    = (Totals){0};
    m->last_tick = m->last_sample = m->reset_at = m->now;
    m->session_ms                               = 0;
    memset(m->traces, 0, sizeof(m->traces));
}

void model_init(Model *m)
{
    memset(m, 0, sizeof(*m));
    m->version       = "";
    m->prefs         = (Preferences){.rotate = true, .volume = 50, .light = LIGHT_AUTO};
    m->prefs.options = (Options){.timeout = 2, .sounds = 7, .preset = LONG_LIFE, .custom_mv = 4100};
    m->brightness    = 1;
    m->capacity      = 2200;  // YS 18650, 3.7 V / 8.14 Wh
    m->calibration   = calibration_defaults;
    archive_init(m);
    m->safety             = CHARGE_SAFETY_REG;
    m->charger.voltage_mv = 4100;
    m->hardware           = true;
    m->status             = LOST;
}
