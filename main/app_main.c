// CellScope on StickS3 K150 and HAT 18650C V1.1.
#include "audio/alerts.h"
#include "board/buttons.h"
#include "board/display.h"
#include "board/imu.h"
#include "board/power.h"
#include "hat/hat.h"
#include "storage/storage.h"
#include "model/model.h"
#include "ui/ui.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

static const char *TAG = "stick_ui";
static Model model;

void app_main(void)
{
    // Hold GPIO38 low before PM1 powers the LCD rail.
    init_backlight();
    model_init(&model);
    const esp_app_desc_t *app = esp_app_get_description();
    model.version             = app->version;
    model.idf_version         = app->idf_ver;
    storage_init(&model);
    buttons_init();
    i2c_master_bus_handle_t bus = board_bus_init();
    i2c_master_dev_handle_t pm  = board_power(bus);
    init_screen(model.portrait);
    init_imu(bus);
    TickType_t epoch = xTaskGetTickCount();
    hat_start(pm, model.charger, epoch);
    alerts_init(bus, pm);
    ui_init(&model, 0);
    ESP_LOGI(TAG, "CellScope ready");
    uint32_t last   = 0;
    TickType_t wake = xTaskGetTickCount();
    while (true) {
        uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount() - epoch);
        lv_tick_inc(now - last);
        last = now;
        model_tick(&model, now);
        hat_poll(&model);
        read_buttons(model.now);
        update_orientation(&model, bus);
        bool refresh = frame_due(&model);
        if (refresh) ui_tick();
        alerts_tick(&model);
        if (refresh) display_refresh();
        display_brightness(model.brightness, epoch);
        storage_tick(&model);
        TickType_t period = pdMS_TO_TICKS(model.motion.sleeping && model.brightness == 0 ? 32 : 17);
        if (!xTaskDelayUntil(&wake, period)) {
            wake = xTaskGetTickCount();
            vTaskDelay(1);
        }
    }
}
