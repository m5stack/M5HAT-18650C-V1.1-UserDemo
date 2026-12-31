#include "board/display.h"
#include "ui/ui.h"
#include <math.h>
#include <string.h>
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "freertos/task.h"
#include "lvgl.h"

static esp_lcd_panel_handle_t panel;
static lv_display_t *display;
static volatile bool first_frame_ready;
static uint16_t *frames[2];
static uint16_t *dma_frame;
#define FRAME_BYTES (WIDTH * HEIGHT * sizeof(uint16_t))

static bool transfer_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    first_frame_ready = true;
    lv_display_flush_ready(ctx);
    return false;
}

static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *pixels)
{
    // LVGL waits for transfer_done before flushing the next full frame.
    // Cache in panel byte order and compose directly into the internal DMA buffer.
    if (!ui_menu_cached()) {
        size_t count        = lv_area_get_size(area);
        const uint16_t *src = (const uint16_t *)pixels;
        for (size_t i = 0; i < count; ++i) dma_frame[i] = __builtin_bswap16(src[i]);
    }
    ui_compose_menu(dma_frame);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, dma_frame));
}

void orient(bool portrait, bool flipped)
{
    int width  = portrait ? HEIGHT : WIDTH;
    int height = portrait ? WIDTH : HEIGHT;
    // The 135-pixel glass starts at column 52 (53 when mirrored).
    bool mirror_x = portrait ? flipped : !flipped;
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, !portrait));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, mirror_x, flipped));
    int col = mirror_x ? 53 : 52;
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, portrait ? col : 40, portrait ? 40 : col));
    lv_display_set_resolution(display, width, height);
    lv_display_set_buffers(display, frames[0], frames[1], FRAME_BYTES, LV_DISPLAY_RENDER_MODE_FULL);
}

void init_backlight(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .timer_num       = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz         = 20000,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t backlight = {
        .gpio_num   = GPIO_NUM_38,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER_0,
        .duty       = 0,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&backlight));
}

void init_screen(bool portrait)
{
    const spi_bus_config_t spi = {
        .sclk_io_num     = 40,
        .mosi_io_num     = 39,
        .miso_io_num     = -1,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = FRAME_BYTES,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &spi, SPI_DMA_CH_AUTO));
    // SPI3 needs internal DMA memory. Keep both LVGL draw buffers in PSRAM.
    dma_frame = spi_bus_dma_memory_alloc(SPI3_HOST, FRAME_BYTES, MALLOC_CAP_INTERNAL);
    ESP_ERROR_CHECK(dma_frame ? ESP_OK : ESP_ERR_NO_MEM);
    lv_init();
    display = lv_display_create(HEIGHT, WIDTH);
    ESP_ERROR_CHECK(display ? ESP_OK : ESP_ERR_NO_MEM);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    for (int i = 0; i < 2; ++i) {
        frames[i] = heap_caps_malloc(FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ESP_ERROR_CHECK(frames[i] ? ESP_OK : ESP_ERR_NO_MEM);
    }
    esp_lcd_panel_io_handle_t io;
    const esp_lcd_panel_io_spi_config_t link = {
        .cs_gpio_num       = 41,
        .dc_gpio_num       = 45,
        .spi_mode          = 0,
        .pclk_hz           = 40000000,
        .trans_queue_depth = 2,
        .lcd_cmd_bits      = 8,
        .lcd_param_bits    = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &link, &io));
    const esp_lcd_panel_dev_config_t screen = {
        .reset_gpio_num = 21,
        .rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &screen, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    vTaskDelay(pdMS_TO_TICKS(120));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    vTaskDelay(pdMS_TO_TICKS(30));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    orient(portrait, false);
    // DISPON drains queued SPI transfers. Clear the visible GRAM before enabling
    // scanout and register the LVGL callback only after this private transfer.
    memset(dma_frame, 0, FRAME_BYTES);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, lv_display_get_horizontal_resolution(display),
                                              lv_display_get_vertical_resolution(display), dma_frame));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
    const esp_lcd_panel_io_callbacks_t callbacks = {.on_color_trans_done = transfer_done};
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(io, &callbacks, display));
    lv_display_set_flush_cb(display, flush);
}

void display_refresh(void)
{
    lv_refr_now(display);
}

void display_brightness(float brightness, TickType_t epoch)
{
    static uint32_t first_frame_ms = 0;
    static bool starting_display   = true;
    static int duty                = 0;
    int next                       = lroundf(900 * brightness);
    if (starting_display) {
        // Allow two 60 Hz scans after the first full DMA frame, then fade in.
        const uint32_t scan_delay_ms = 34, fade_ms = 100;
        uint32_t frame_time = pdTICKS_TO_MS(xTaskGetTickCount() - epoch);
        if (!first_frame_ms && first_frame_ready) {
            first_frame_ms = frame_time;
        }
        uint32_t elapsed = frame_time - first_frame_ms;
        if (!first_frame_ms || elapsed < scan_delay_ms)
            next = 0;
        else if (elapsed < scan_delay_ms + fade_ms)
            next = next * (elapsed - scan_delay_ms) / fade_ms;
        else
            starting_display = false;
    }
    if (next != duty) {
        duty = next;
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
    }
}
