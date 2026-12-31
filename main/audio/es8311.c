#include "audio/es8311.h"
#include "audio/buzzer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

bool amplifier(i2c_master_dev_handle_t pm, bool enable)
{
    uint8_t out[] = {0x11, 0};
    if (i2c_master_transmit_receive(pm, out, 1, out + 1, 1, 15) != ESP_OK) return false;
    if (enable)
        out[1] |= BIT(3);
    else
        out[1] &= ~BIT(3);
    return i2c_master_transmit(pm, out, 2, 15) == ESP_OK;
}

bool codec_setup(i2c_master_dev_handle_t codec)
{
    // StickS3 ES8311 uses BCLK x8. Keep clocks running across short key clicks.
    static const uint8_t setup[][2] = {
        {0, 0x80}, {1, 0xb5},    {2, 0x18}, {0x09, 0x0c}, {0x0d, 1},
        {0x12, 0}, {0x13, 0x10}, {0x31, 0}, {0x32, 0xbf}, {0x37, 8},
    };
    for (size_t i = 0; i < sizeof(setup) / sizeof(setup[0]); ++i) {
        if (i2c_master_transmit(codec, setup[i], 2, 20) != ESP_OK) {
            ESP_LOGW("alerts", "ES8311 write failed at reg %02x", setup[i][0]);
            return false;
        }
    }
    uint8_t reg = 0x32, gain;
    if (i2c_master_transmit_receive(codec, &reg, 1, &gain, 1, 20) != ESP_OK || gain != 0xbf) return false;
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_LOGI("alerts", "ES8311 DAC ready, gain=0x%02x, I2S %d Hz", gain, BUZZER_RATE);
    return true;
}
