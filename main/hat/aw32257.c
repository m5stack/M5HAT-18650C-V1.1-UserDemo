#include "hat/aw32257.h"
#include "hat/bus.h"
#include "esp_log.h"

PowerResult aw_set(HatPower *power, uint8_t reg, uint8_t val, uint8_t mask)
{
    uint8_t bytes[] = {reg, val}, actual;
    if (i2c_master_transmit(power->aw, bytes, sizeof(bytes), 15) != ESP_OK) {
        ESP_LOGE("hat", "AW REG%02x write failed", reg);
        return POWER_BUS;
    }
    if (!read_bytes(power->aw, reg, &actual, 1)) {
        ESP_LOGE("hat", "AW REG%02x read failed", reg);
        return POWER_BUS;
    }
    if ((actual ^ val) & mask) {
        ESP_LOGW("hat", "AW REG%02x expected=%02x actual=%02x mask=%02x", reg, val, actual, mask);
        return POWER_WRITE;
    }
    return POWER_OK;
}

uint8_t voltage_reg(unsigned mv, bool otg)
{
    // Keep VOREG at the user's limit. OTG_PL is high, OTG_EN follows the mode.
    return ((mv - 3500) / 20 << 2) | (otg ? 3 : 2);
}

PowerResult configure_boost(HatPower *power)
{
    uint8_t config;
    if (!read_bytes(power->aw, 0x0a, &config, 1)) return POWER_BUS;
    return aw_set(power, 0x0a, config & 0xfc, 3);  // 5.05 V
}

PowerResult set_targets(HatPower *power, Charger cfg)
{
    if (!charger_limits_valid(cfg.current_code, cfg.voltage_mv) || cfg.current_code > (power->safety >> 4))
        return POWER_FAULT;
    uint8_t current    = (cfg.current_code << 3) | 1;  // RESET=0, termination ~136 mA
    PowerResult result = aw_set(power, 2, voltage_reg(cfg.voltage_mv, false), 0xff);
    return result == POWER_OK ? aw_set(power, 4, current, 0x7f) : result;
}

bool init_aw(HatPower *power)
{
    uint8_t id, limits[] = {6, CHARGE_SAFETY_REG};
    // REG06 locks on first access to any other register until a power cycle.
    if (i2c_master_probe(power->bus, AW_ADDR, 15) != ESP_OK ||
        i2c_master_transmit(power->aw, limits, sizeof(limits), 15) != ESP_OK ||
        !read_bytes(power->aw, 6, &power->safety, 1) || !read_bytes(power->aw, 3, &id, 1) || (id & 0xf8) != 0x50)
        return false;
    ESP_LOGI("hat", "AW32257 ID=%02x safety=%02x", id, power->safety);
    power->applied = power->preferred;
    Charger cap    = {.current_code = charge_max_code(power->safety)};
    if (power->applied.current_code > cap.current_code) power->applied.current_code = cap.current_code;
    // Never change the targets while the previous mode may still be active.
    if (aw_set(power, 1, AW_OFF, 0x3f) != POWER_OK) return false;
    if (set_targets(power, power->applied) != POWER_OK) return false;
    ESP_LOGI("hat", "REG06=%02x, effective limit %u mA / 4200 mV", power->safety, charge_ma(&cap));
    if (configure_boost(power) != POWER_OK) return false;
    ESP_LOGI("hat", "Verified %u mA / %u mV, charging OFF, OTG OFF", charge_ma(&power->applied),
             power->applied.voltage_mv);
    return true;
}

PowerResult read_aw(HatPower *power, Reading *r)
{
    uint8_t regs[11];
    // Read the boost registers by address, independently of the charger block.
    if (!read_bytes(power->aw, 0, regs, 7) || !read_bytes(power->aw, 9, &regs[9], 1) ||
        !read_bytes(power->aw, 10, &regs[10], 1))
        return POWER_BUS;
    if ((regs[3] & 0xf8) != 0x50) return POWER_WRITE;
    r->state       = (regs[0] >> 4) & 3;
    r->boost       = regs[0] & 8;
    r->fault       = regs[0] & 7;
    r->boost_fault = regs[9] & 7;
    r->cd          = regs[5] & 8;
    r->dpm         = regs[5] & 16;
    r->safety      = regs[6];
    r->cfg         = (Charger){
                .enabled      = !(regs[1] & 5),
                .otg          = !!(regs[1] & 1),
                .current_code = (regs[4] >> 3) & 15,
                .voltage_mv   = 3500 + 20 * (regs[2] >> 2),
    };
    r->input = !r->boost && (r->state == 1 || r->state == 2 || r->fault == 1 || r->fault == 2 || (regs[5] & 16));
    // Boost uses a different CEN/TE pair. Charge termination must be enabled again on exit.
    uint8_t expected = r->cfg.otg ? AW_OTG : r->cfg.enabled ? AW_CHARGE : AW_OFF;
    bool mode_ok     = (regs[1] & 0x3f) == expected;
    r->safety_error  = regs[6] != power->safety || r->cfg.current_code > (regs[6] >> 4) ||
                      !charger_limits_valid(r->cfg.current_code, r->cfg.voltage_mv) || !mode_ok ||
                      (regs[2] & 3) != (r->cfg.otg ? 3 : 2) || (regs[4] & 7) != 1 || (regs[10] & 3);
    return r->safety_error ? POWER_WRITE : POWER_OK;
}
