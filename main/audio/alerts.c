#include "audio/alerts.h"
#include "model/model.h"
#include "audio/es8311.h"

#include <stdatomic.h>
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static TaskHandle_t player;
static atomic_bool codec_ready;
static i2s_chan_handle_t tx;
static i2c_master_dev_handle_t pm, codec;

static bool play_tone(unsigned volume, Tone tone)
{
    int16_t block[BUZZER_FRAMES * 2];
    int count = tone_blocks(tone);
    for (int i = 0; i < count; ++i) {
        buzzer_block(block, volume, tone, i);
        size_t written = 0;
        if (i2s_channel_write(tx, block, sizeof(block), &written, 40) != ESP_OK || written != sizeof(block))
            return false;
    }
    return true;
}

static void alert_task(void *arg)
{
    codec_ready = codec_setup(codec);
    bool active = false;
    for (;;) {
        uint32_t request = 0;
        // Leave the PA warmed up between consecutive key presses. DMA sends silence.
        TickType_t wait = active ? pdMS_TO_TICKS(250) : portMAX_DELAY;
        if (!active && !codec_ready) wait = pdMS_TO_TICKS(5000);
        if (!xTaskNotifyWait(0, UINT32_MAX, &request, wait) || !(request & 0xff)) {
            if (active && amplifier(pm, false))
                active = false;
            else if (!active && !codec_ready)
                codec_ready = codec_setup(codec);
            continue;
        }
        if (!codec_ready) codec_ready = codec_setup(codec);
        if (!codec_ready) continue;
        if (!active) {
            if (!amplifier(pm, true)) {
                codec_ready = false;
                ESP_LOGW("alerts", "Amplifier enable failed");
                amplifier(pm, false);
                continue;
            }
            active = true;
            // On StickS3 the first ~40 ms of PCM can be lost during PA startup.
            vTaskDelay(pdMS_TO_TICKS(65));
        }
        if (!play_tone(request & 0xff, (Tone)(request >> 8))) {
            codec_ready = false;
            ESP_LOGW("alerts", "Incomplete I2S write");
        }
    }
}

void alerts_init(i2c_master_bus_handle_t bus, i2c_master_dev_handle_t onboard_pm)
{
    pm                            = onboard_pm;
    const i2c_device_config_t dev = {.device_address = 0x18, .scl_speed_hz = 100000};
    i2s_chan_config_t chan        = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num             = 3;
    chan.dma_frame_num            = BUZZER_FRAMES / 2;
    chan.auto_clear               = true;
    const i2s_std_config_t fmt    = {
           .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(BUZZER_RATE),
           .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
           .gpio_cfg = {.mclk = 18, .bclk = 17, .ws = 15, .dout = 14, .din = I2S_GPIO_UNUSED},
    };
    if (i2c_master_bus_add_device(bus, &dev, &codec) != ESP_OK) goto unavailable;
    if (i2s_new_channel(&chan, &tx, NULL) != ESP_OK) goto remove_codec;
    if (i2s_channel_init_std_mode(tx, &fmt) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) goto delete_channel;
    if (xTaskCreate(alert_task, "alert", 3584, NULL, 2, &player) == pdPASS) return;

    player = NULL;
    i2s_channel_disable(tx);
delete_channel:
    i2s_del_channel(tx);
    tx = NULL;
remove_codec:
    i2c_master_bus_rm_device(codec);
    codec = NULL;
unavailable:
    ESP_LOGW("alerts", "Speaker unavailable");
}

void alerts_tick(Model *m)
{
    m->audio_ok = codec_ready;
    Tone tone   = take_feedback(m);
    if (player && tone != TONE_NONE) {
        uint32_t request = ((uint32_t)tone << 8) | m->prefs.volume;
        xTaskNotify(player, request, eSetValueWithOverwrite);
    }
}
