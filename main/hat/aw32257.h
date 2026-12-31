#pragma once

#include "hat/power.h"

#define AW_OFF    0x3c  // TE=1, CEN=1, HZ=0, OPA=0
#define AW_CHARGE 0x38
#define AW_OTG    0x31  // Set REG02[1:0] to 11 before switching REG01 to boost mode.

PowerResult aw_set(HatPower *power, uint8_t reg, uint8_t val, uint8_t mask);
uint8_t voltage_reg(unsigned mv, bool otg);
PowerResult configure_boost(HatPower *power);
PowerResult set_targets(HatPower *power, Charger cfg);
bool init_aw(HatPower *power);
PowerResult read_aw(HatPower *power, Reading *r);
