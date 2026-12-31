#pragma once

#include "model/types.h"

// R7 = 30 mOhm. Code 2 is the highest AW32257 step below the HAT's 1 A rating.
enum {
    CHARGE_LIMIT_MA      = 1000,
    CHARGE_MAX_CODE      = 2,
    CHARGE_CURRENT_COUNT = CHARGE_MAX_CODE + 1,
    CHARGE_SAFETY_REG    = CHARGE_MAX_CODE << 4,  // REG06 VSAFE = 0 (4.20 V)
};

typedef struct {
    bool enabled, otg;
    unsigned current_code, voltage_mv;
} Charger;
typedef enum {
    POWER_OK,
    POWER_OFFLINE,
    POWER_INPUT,
    POWER_FAULT,
    POWER_WRITE,
    POWER_BUS,
    POWER_OTG_START,
    POWER_BOOST_FAULT
} PowerResult;
typedef enum { LONG_LIFE, DAILY, FULL_CHARGE, CUSTOM } Preset;
typedef struct {
    uint8_t timeout, sounds, preset, custom_code;
    uint16_t custom_mv;
} Options;

bool options_valid(Options options);
unsigned restore_charge_code(unsigned saved_code);
unsigned charge_max_code(uint8_t safety);
Charger preset_limits(const Model *m, Preset mode);
void limits_applied(Model *m, Preset mode);
bool charger_limits_valid(unsigned code, unsigned mv);
unsigned charge_ma(const Charger *charger);
bool charger_change(Model *m, int row);
bool charger_preset(Model *m, Preset mode);
