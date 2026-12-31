#include "hat/worker.h"
#include "hat/bus.h"
#include "freertos/task.h"

static void read_host(i2c_master_dev_handle_t pm, Reading *r)
{
    r->host_volts    = 0;
    r->host_supplied = r->host_charging = r->host_enabled = false;
    uint8_t v[6], pins, power[3];
    if (read_bytes(pm, 0x22, v, sizeof(v)) && read_bytes(pm, 0x12, &pins, 1)) {
        unsigned mv = v[0] | (v[1] << 8);
        if (mv >= 2000 && mv <= 4600) r->host_volts = mv * 0.001f;
        r->host_charging = !(pins & 1);
        // PWR_SRC and PWR_CFG. Check actual rail voltage as well as source presence.
        if (read_bytes(pm, 0x04, power, sizeof(power))) {
            unsigned vin     = v[2] | (v[3] << 8);
            unsigned ext     = v[4] | (v[5] << 8);
            r->host_supplied = ((power[0] & 1) && vin >= 4400 && vin <= 5500) ||
                               ((power[0] & 2) && !(power[2] & 8) && ext >= 4400 && ext <= 5500);
            r->host_enabled = power[2] & 1;
        }
    }
}

void power_task(void *arg)
{
    HatWorker *worker          = arg;
    HatPower *power            = &worker->power;
    unsigned sequence          = 0;
    PowerResult result         = POWER_OK;
    uint8_t result_boost_fault = 0;
    TickType_t next_sample     = xTaskGetTickCount();
    Reading r                  = {0};
    for (;;) {
        TickType_t now    = xTaskGetTickCount();
        bool due          = (int32_t)(now - next_sample) >= 0;
        bool was_starting = power->startup.stage != BOOST_IDLE;
        if (due && !was_starting) {
            r = (Reading){0};
            sample_power(power, &r);
        }
        Request cmd;
        bool received = xQueueReceive(worker->commands, &cmd, 0);
        if (received) {
            result = apply_request(power, &r, cmd);
            if (power->startup.stage == BOOST_IDLE) sequence = cmd.sequence;
        } else if (was_starting && (int32_t)(now - power->startup.next) >= 0) {
            result = boost_step(power, &r);
            if (power->startup.stage == BOOST_IDLE) sequence = power->startup.request.sequence;
        }
        bool finished = (received || was_starting) && power->startup.stage == BOOST_IDLE;
        if (due || finished) {
            if (due) {
                next_sample += pdMS_TO_TICKS(100);
                if ((int32_t)(now - next_sample) >= 0) next_sample = now + pdMS_TO_TICKS(100);
            }
            r.captured_ms = pdTICKS_TO_MS(now - worker->sample_epoch);
            if (finished || power->startup.stage != BOOST_IDLE) r.status = classify(&r);
            read_host(power->pm, &r);
            r.sequence = sequence;
            if (finished) result_boost_fault = r.result_boost_fault;
            r.result                     = result;
            Reading published            = r;
            published.result_boost_fault = result_boost_fault;
            if (xQueueSend(worker->readings, &published, 0) != pdTRUE) {
                // Never block protection checks. A dropped reading leaves a real gap in the trace.
                Reading oldest;
                xQueueReceive(worker->readings, &oldest, 0);
                xQueueSend(worker->readings, &published, 0);
            }
        }
        TickType_t wake = next_sample;
        if (power->startup.stage != BOOST_IDLE && (int32_t)(power->startup.next - wake) < 0) wake = power->startup.next;
        int32_t delay = (int32_t)(wake - xTaskGetTickCount());
        if (delay > 0) vTaskDelay(delay);
    }
}
