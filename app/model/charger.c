#include "model/model.h"

// AW32257 V1.5 pp. 30-31. REG04[6:3] and REG06[7:4] share the same steps.
// R12 measures net cell current separately.
static const unsigned current_steps[CHARGE_CURRENT_COUNT] = {546, 682, 955};

unsigned restore_charge_code(unsigned saved_code)
{
    // Only migrate the retired 1091 mA setting. Other invalid codes must fail validation.
    return saved_code == 3 ? CHARGE_MAX_CODE : saved_code;
}

unsigned charge_max_code(uint8_t safety)
{
    unsigned hardware_max = safety >> 4;
    return hardware_max < CHARGE_MAX_CODE ? hardware_max : CHARGE_MAX_CODE;
}

unsigned charge_ma(const Charger *charger)
{
    return charger->current_code < CHARGE_CURRENT_COUNT ? current_steps[charger->current_code] : 0;
}

bool charger_limits_valid(unsigned code, unsigned mv)
{
    return code < CHARGE_CURRENT_COUNT && mv >= 3900 && mv <= 4200 && mv % 20 == 0;
}

bool options_valid(Options o)
{
    return o.timeout < 5 && o.sounds <= 7 && o.preset <= CUSTOM && charger_limits_valid(o.custom_code, o.custom_mv);
}

Charger preset_limits(const Model *m, Preset mode)
{
    const Options *o      = &m->prefs.options;
    const unsigned mv[]   = {4100, 4160, 4200, o->custom_mv};
    const unsigned code[] = {0, 1, 0, o->custom_code};
    return (Charger){.current_code = code[mode], .voltage_mv = mv[mode]};
}

void limits_applied(Model *m, Preset mode)
{
    Options *o = &m->prefs.options;
    o->preset  = mode;
    if (mode == CUSTOM) {
        o->custom_code = m->charger.current_code;
        o->custom_mv   = m->charger.voltage_mv;
    }
    m->save_prefs = true;
}
