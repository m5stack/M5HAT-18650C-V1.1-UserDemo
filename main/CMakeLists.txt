include(../app/sources.cmake)

idf_component_register(
    SRCS
        "app_main.c"
        "board/power.c" "board/display.c" "board/imu.c" "board/buttons.c"
        "audio/alerts.c" "audio/es8311.c"
        "storage/storage.c" "storage/preferences.c" "storage/history.c"
        "hat/hat.c" "hat/bus.c" "hat/worker.c" "hat/power.c" "hat/ina226.c" "hat/aw32257.c"
        ${CELLSCOPE_MODEL_SOURCES} ${CELLSCOPE_UI_SOURCES}
    INCLUDE_DIRS "." "../app"
    PRIV_REQUIRES
        esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_driver_spi esp_driver_i2s
        esp_lcd esp_timer nvs_flash esp_psram esp_app_format
)
