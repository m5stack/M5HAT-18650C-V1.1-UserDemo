#include "board/imu.h"
#include "board/display.h"
#include "model/model.h"
#include "bmi270.h"
#include "esp_log.h"
#include <stddef.h>

static const char *TAG = "stick_ui";
static bmi270_handle_t *imu;

void init_imu(i2c_master_bus_handle_t bus)
{
    const bmi270_driver_config_t driver = {
        .addr      = BMI270_I2C_ADDRESS_L,
        .interface = BMI270_USE_I2C,
        .i2c_bus   = bus,
    };
    const bmi270_config_t config = {
        .acce_odr   = BMI270_ACC_ODR_50_HZ,
        .acce_range = BMI270_ACC_RANGE_2_G,
        .gyro_odr   = BMI270_GYR_ODR_50_HZ,
        .gyro_range = BMI270_GYR_RANGE_2000_DPS,
    };
    if (bmi270_create(&driver, &imu) == ESP_OK) {
        if (bmi270_start(imu, &config) == ESP_OK) {
            ESP_LOGI(TAG, "BMI270 ready");
            return;
        }
        bmi270_delete(imu);
    }
    imu = NULL;
    ESP_LOGW(TAG, "BMI270 unavailable, keeping current layout");
}

void update_orientation(Model *m, i2c_master_bus_handle_t bus)
{
    static uint32_t last_sample, since, retry;
    static unsigned failures;
    static bool flipped, candidate;
    const uint32_t now = m->now;
    bool portrait      = m->portrait;
    if (!imu && now - retry >= 10000) {
        retry = now;
        if (i2c_master_probe(bus, BMI270_I2C_ADDRESS_L, 15) == ESP_OK) init_imu(bus);
    }
    if (imu && now - last_sample >= (m->motion.sleeping ? 16 : 32)) {
        last_sample = now;
        float x, y, z;
        m->imu_ok = bmi270_get_acce_data(imu, &x, &y, &z) == ESP_OK;
        if (m->imu_ok) {
            failures = 0;
            // StickS3 X points toward USB, Y toward the side switch.
            motion_sample(&m->motion, y, -x, z, now);
            bool reverse = m->motion.candidate ? x > 0 : y < 0;
            if (!m->motion.tracking || reverse != candidate) since = now;
            candidate = reverse;
        } else if (++failures >= 3) {
            bmi270_delete(imu);
            imu                = NULL;
            retry              = now;
            failures           = 0;
            m->motion.tracking = m->motion.face_down = false;
        }
    }
    motion_tick(m);
    if (m->prefs.rotate && m->motion.tracking && m->motion.candidate == m->portrait && now - since >= 320 &&
        now - m->motion.since >= 320 && (portrait != m->portrait || flipped != candidate)) {
        flipped  = candidate;
        portrait = m->portrait;
        orient(portrait, flipped);
    }
    m->portrait = portrait;
}
