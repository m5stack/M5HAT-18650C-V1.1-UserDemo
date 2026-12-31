#include "hat/power.h"
#include "hat/ina226.h"
#include "hat/aw32257.h"
#include "hat/bus.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <math.h>

static bool matches(const Reading *r, Charger cfg)
{
    return r->cfg.enabled == cfg.enabled && r->cfg.otg == cfg.otg && r->boost == cfg.otg &&
           r->cfg.voltage_mv == cfg.voltage_mv && r->cfg.current_code == cfg.current_code;
}

Status classify(const Reading *r)
{
    if (!r->cell.valid) return LOST;
    if (r->cell.volts < 1 || (!r->boost && r->fault == 7)) return NO_CELL;
    if (r->cell.volts > 4.25f) return HIGH_CELL;
    // INA226 reports negative current into the cell. Keep the separate discharge limit.
    if (r->cell.ma < -CHARGE_LIMIT_MA || r->cell.ma > 2000) return OVER_CURRENT;
    if (!r->online) return FAULT;
    // 2 = sleep, 3 = weak/missing input (also reported with cable removed).
    if (r->boost && r->boost_fault) return FAULT;
    if (!r->boost && (r->fault == 1 || r->fault >= 4 || (r->state == 3 && !r->fault) || (r->cfg.enabled && r->cd)))
        return FAULT;
    if (r->cell.volts < 3.3f) return LOW_CELL;
    if (r->boost) return OTG_OUT;
    if (fabsf(r->cell.ma) < 5) return IDLE;
    return r->cell.ma > 0 ? DISCHARGE : CHARGE;
}

static PowerResult stop_power(HatPower *power, Reading *r)
{
    power->applied.otg = power->applied.enabled = false;
    // Both OPA_MODE and OTG_EN can enable VBUS. Attempt both writes even on a bus error.
    PowerResult result = aw_set(power, 1, AW_OFF, 0x3f);
    PowerResult pin    = aw_set(power, 2, voltage_reg(power->applied.voltage_mv, false), 0xff);
    if (result == POWER_OK) result = pin;
    if (result == POWER_OK) result = read_aw(power, r);
    if (result == POWER_OK && !matches(r, power->applied)) result = POWER_WRITE;
    if (result != POWER_OK) {
        power->aw_ready = r->online = false;
        ESP_LOGE("hat", "Cannot verify power off");
    }
    return result;
}

static PowerResult finish_request(HatPower *power, Reading *r, Charger target, PowerResult result)
{
    power->startup.stage = BOOST_IDLE;
    if (result == POWER_OK && !matches(r, target)) result = POWER_WRITE;
    if (result == POWER_OK && (target.otg || target.enabled) && classify(r) >= OVER_CURRENT) result = POWER_FAULT;
    if (result != POWER_OK) {
        PowerResult stopped = stop_power(power, r);
        return stopped == POWER_OK ? result : stopped;
    }
    power->applied   = target;
    power->preferred = (Charger){.current_code = target.current_code, .voltage_mv = target.voltage_mv};
    return POWER_OK;
}

PowerResult apply_request(HatPower *power, Reading *r, Request cmd)
{
    Charger target        = cmd.target;
    r->result_boost_fault = 0;
    if (cmd.cancel) {
        power->startup.stage = BOOST_IDLE;
        if (!r->online && !power->aw_ready) return POWER_OFFLINE;
        return stop_power(power, r);
    }
    if (!r->online) return POWER_OFFLINE;
    if (!matches(r, cmd.before)) return POWER_FAULT;
    if (!charger_limits_valid(target.current_code, target.voltage_mv) || target.current_code > (power->safety >> 4) ||
        (target.otg && target.enabled))
        return POWER_FAULT;
    if (!target.enabled && !target.otg && (cmd.before.enabled || cmd.before.otg)) return stop_power(power, r);
    if (target.otg &&
        (target.voltage_mv != power->applied.voltage_mv || target.current_code != power->applied.current_code))
        return POWER_FAULT;
    if (target.otg && (r->input || r->cfg.enabled || r->cell.ma < -5)) return POWER_INPUT;
    if ((target.enabled || target.otg) &&
        (!r->cell.valid || r->status >= OVER_CURRENT || r->boost || (target.otg && r->cell.volts < 3.4f) ||
         (target.enabled && (r->cd || r->cell.volts < 3))))
        return POWER_FAULT;

    PowerResult result = aw_set(power, 1, AW_OFF, 0x3f);
    if (result == POWER_OK && target.otg) {
        result = configure_boost(power);
        if (result == POWER_OK) result = aw_set(power, 2, voltage_reg(target.voltage_mv, true), 0xff);
        if (result == POWER_OK) {
            power->startup.request = cmd;
            power->startup.polls   = 0;
            power->startup.stage   = BOOST_ARM;
            power->startup.started = xTaskGetTickCount();
            power->startup.next    = power->startup.started + pdMS_TO_TICKS(10);
            return POWER_OK;  // Acknowledge only when the final readback succeeds.
        }
    } else if (result == POWER_OK) {
        result = set_targets(power, target);
        if (result == POWER_OK && target.enabled) result = aw_set(power, 1, AW_CHARGE, 0x3f);
        if (result == POWER_OK) result = read_aw(power, r);
    }
    return finish_request(power, r, target, result);
}

// One bus operation group per wake. Only the first arm step can enable OPA_MODE.
PowerResult boost_step(HatPower *power, Reading *r)
{
    TickType_t now = xTaskGetTickCount();
    Charger target = power->startup.request.target;
    if (now - power->startup.started > pdMS_TO_TICKS(520))
        return finish_request(power, r, target, r->result_boost_fault ? POWER_BOOST_FAULT : POWER_OTG_START);
    if (power->startup.stage == BOOST_ARM) {
        r->cell = sample_cell(power);
        if (!r->cell.valid || r->cell.volts < 3.4f || r->cell.volts > 4.25f || fabsf(r->cell.ma) > 2000)
            return finish_request(power, r, target, POWER_FAULT);
        if (r->cell.ma < -5) return finish_request(power, r, target, POWER_INPUT);
        uint8_t bytes[] = {1, AW_OTG};
        if (i2c_master_transmit(power->aw, bytes, sizeof(bytes), 15) != ESP_OK)
            return finish_request(power, r, target, POWER_BUS);
        power->startup.stage = BOOST_POLL;
        power->startup.next  = xTaskGetTickCount() + pdMS_TO_TICKS(5);
        return POWER_OK;
    }
    uint8_t status, control, fault;
    if (!read_bytes(power->aw, 0, &status, 1) || !read_bytes(power->aw, 1, &control, 1) ||
        !read_bytes(power->aw, 9, &fault, 1))
        return finish_request(power, r, target, POWER_BUS);
    power->startup.polls++;
    r->result_boost_fault = fault & 7;
    unsigned charge_fault = status & 7;
    unsigned state        = (status >> 4) & 3;
    bool boost            = status & 8;
    bool mode             = (control & 0x3f) == AW_OTG;
    // Real hardware transitions F3 -> C3 -> C8 while REG09 may still read 3.
    bool transient = mode && (status & 0x80) && !boost && (state == 0 || state == 3) && charge_fault == 3 &&
                     r->result_boost_fault == 3;
    if (r->result_boost_fault && !transient) return finish_request(power, r, target, POWER_BOOST_FAULT);
    if (!mode) return finish_request(power, r, target, POWER_WRITE);
    if (!boost && (state == 1 || state == 2 || charge_fault == 1 || charge_fault == 2))
        return finish_request(power, r, target, POWER_INPUT);
    if (!boost && (charge_fault >= 4 || (state == 3 && !charge_fault)))
        return finish_request(power, r, target, POWER_FAULT);
    r->cell = sample_cell(power);
    if (!r->cell.valid || r->cell.volts > 4.25f || fabsf(r->cell.ma) > 2000)
        return finish_request(power, r, target, POWER_FAULT);
    if (r->cell.volts < 3.4f) return finish_request(power, r, target, transient ? POWER_BOOST_FAULT : POWER_FAULT);
    if (r->cell.ma < -5) return finish_request(power, r, target, POWER_INPUT);
    if (boost) {
        PowerResult result = read_aw(power, r);
        if (result != POWER_BUS && r->boost_fault) {
            r->result_boost_fault = r->boost_fault;
            result                = POWER_BOOST_FAULT;
        }
        return finish_request(power, r, target, result);
    }
    if (power->startup.polls >= 50)
        return finish_request(power, r, target, transient ? POWER_BOOST_FAULT : POWER_OTG_START);
    power->startup.next = now + pdMS_TO_TICKS(10);
    return POWER_OK;
}

void sample_power(HatPower *power, Reading *r)
{
    r->cell = sample_cell(power);
    if (!power->aw_ready) power->aw_ready = init_aw(power);
    if (power->aw_ready) {
        r->online = read_aw(power, r) == POWER_OK;
        if (power->applied.otg && r->boost_fault) {
            uint8_t cause = r->boost_fault;
            ESP_LOGW("hat", "Boost fault %d", r->boost_fault);
            stop_power(power, r);
            r->boost_fault = cause;
            r->status      = FAULT;
            return;
        }
        if (!r->online || !matches(r, power->applied)) {
            bool mismatch = r->safety_error || r->online;
            stop_power(power, r);
            r->safety_error = mismatch;
            power->aw_ready = r->online = false;
        }
    }
    r->status = classify(r);
    if (r->online && (power->applied.otg || power->applied.enabled) &&
        (r->status >= OVER_CURRENT || (power->applied.otg && r->status == LOW_CELL) || r->cell.volts < 3)) {
        uint8_t fault = r->fault;
        stop_power(power, r);
        if (fault) r->fault = fault;
    }
}
