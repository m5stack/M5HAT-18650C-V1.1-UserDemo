#include "board/buttons.h"
#include "ui/ui.h"
#include "driver/gpio.h"
#include "esp_err.h"

void buttons_init(void)
{
    const gpio_config_t keys = {
        .pin_bit_mask = BIT64(11) | BIT64(12),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&keys));
}

void read_buttons(uint32_t now)
{
    static const gpio_num_t pins[] = {GPIO_NUM_11, GPIO_NUM_12};
    static bool raw[2], stable[2];
    static uint32_t changed[2];
    for (int i = 0; i < 2; ++i) {
        bool down = !gpio_get_level(pins[i]);
        if (raw[i] != down) {
            raw[i]     = down;
            changed[i] = now;
        }
        if (stable[i] != down && now - changed[i] >= 12) {
            stable[i] = down;
            ui_key(i + 1, down);
        }
    }
}
