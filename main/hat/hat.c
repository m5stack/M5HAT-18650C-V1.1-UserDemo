#include "hat/hat.h"
#include "hat/worker.h"
#include "hat/bus.h"
#include "model/model.h"
#include "freertos/task.h"

static HatWorker worker;
static unsigned requested;
static bool queue_change(Model *m, Charger target, Preset mode)
{
    Request cmd         = {.before = m->charger, .target = target, .sequence = ++requested};
    m->requested_preset = mode;
    m->result           = POWER_OK;
    m->pending          = xQueueSend(worker.commands, &cmd, 0) == pdTRUE;
    m->starting_otg     = m->pending && target.otg;
    return m->pending;
}

bool charger_preset(Model *m, Preset mode)
{
    if (mode > CUSTOM || !m->charger_online || m->pending || m->charger.enabled || m->charger.otg) return false;
    Charger target = preset_limits(m, mode);
    if (target.current_code > charge_max_code(m->safety)) return false;
    return queue_change(m, target, mode);
}

bool charger_change(Model *m, int row)
{
    if (row == 3 && m->pending && m->starting_otg) {
        Request cancel = {.sequence = requested + 1, .cancel = true};
        if (xQueueOverwrite(worker.commands, &cancel) != pdTRUE) return false;
        requested       = cancel.sequence;
        m->starting_otg = false;
        return true;
    }
    if (!m->charger_online || m->pending) return false;
    Charger target = m->charger;
    switch (row) {
        case 0:
            target.current_code = (target.current_code + 1) % (charge_max_code(m->safety) + 1);
            break;
        case 1:
            target.voltage_mv = target.voltage_mv >= 4200 ? 3900 : target.voltage_mv + 20;
            break;
        case 2:
            target.enabled = !target.enabled;
            break;
        case 3:
            target.otg = !target.otg;
            break;
        default:
            return false;
    }
    if (target.otg && (row != 3 || target.enabled)) return false;
    return queue_change(m, target, row <= 1 ? CUSTOM : m->prefs.options.preset);
}

static void consume_reading(Model *m, Reading r)
{
    if (m->pending && r.sequence == requested) {
        m->starting_otg = m->pending = false;
        m->result                    = r.result;
        m->result_boost_fault        = r.result_boost_fault;
        if (r.result_boost_fault) m->last_fault = r.result_boost_fault << 3;
        m->result_at = m->now;
        if (r.result == POWER_OK && r.online) {
            if (r.cfg.current_code != m->charger.current_code || r.cfg.voltage_mv != m->charger.voltage_mv ||
                m->requested_preset != m->prefs.options.preset) {
                m->charger = r.cfg;
                limits_applied(m, m->requested_preset);
            }
            m->event_tone = TONE_SAVED;
        } else
            m->event_tone = TONE_ERROR;
    }
    m->charger_online = r.online;
    m->charger        = r.online ? r.cfg : (Charger){0};
    m->charge_fault   = r.fault;
    m->boost_fault    = r.boost_fault;
    m->charge_state   = r.state;
    m->safety         = r.safety;
    m->safety_error   = r.safety_error;
    m->cd             = r.cd;
    m->dpm            = r.dpm;
    m->usb            = r.input;
    m->ina_ok         = r.cell.valid;
    if (r.status == NO_CELL) r.cell.valid = false;
    // Keep the charger's raw protection decisions independent of user calibration.
    model_measure(m, r.captured_ms, r.cell, r.status);
    host_measure(m, r.captured_ms, r.host_volts, r.host_charging, r.host_supplied, r.host_enabled);
}

void hat_poll(Model *m)
{
    uint32_t now = m->now;
    Reading r;
    while (xQueueReceive(worker.readings, &r, 0)) {
        if ((int32_t)(r.captured_ms - m->last_sample) < 0) r.captured_ms = m->last_sample;
        consume_reading(m, r);
    }
    m->now = now;
    if ((int32_t)(now - m->last_sample) > 500) {
        m->charger_online = false;
        m->ina_ok         = false;
        host_measure(m, now, 0, false, false, false);
        model_measure(m, now, (Sample){0}, LOST);
    }
}

void hat_start(i2c_master_dev_handle_t onboard_pm, Charger limits, TickType_t epoch)
{
    worker.sample_epoch               = epoch;
    worker.power.preferred            = (Charger){.current_code = limits.current_code, .voltage_mv = limits.voltage_mv};
    const i2c_master_bus_config_t cfg = {
        .i2c_port                     = I2C_NUM_1,
        .sda_io_num                   = 8,
        .scl_io_num                   = 0,
        .clk_source                   = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt            = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &worker.power.bus));
    i2c_device_config_t dev = {.device_address = INA_ADDR, .scl_speed_hz = 100000};
    ESP_ERROR_CHECK(i2c_master_bus_add_device(worker.power.bus, &dev, &worker.power.ina));
    dev.device_address = AW_ADDR;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(worker.power.bus, &dev, &worker.power.aw));
    worker.power.pm = onboard_pm;
    worker.commands = xQueueCreate(1, sizeof(Request));
    worker.readings = xQueueCreate(6, sizeof(Reading));
    ESP_ERROR_CHECK(worker.commands && worker.readings ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(power_task, "hat", 4096, &worker, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
