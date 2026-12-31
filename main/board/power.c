#include "board/power.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "stick_ui";

i2c_master_bus_handle_t board_bus_init(void)
{
    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t onboard = {
        .i2c_port                     = I2C_NUM_0,
        .sda_io_num                   = 47,
        .scl_io_num                   = 48,
        .clk_source                   = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt            = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&onboard, &bus));
    return bus;
}

static esp_err_t pm_update(i2c_master_dev_handle_t pm, uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t bytes[] = {reg, 0};
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(pm, bytes, 1, bytes + 1, 1, 50), TAG, "PM1 read");
    uint8_t before = bytes[1];
    bytes[1]       = (before & ~mask) | (value & mask);
    ESP_RETURN_ON_ERROR(i2c_master_transmit(pm, bytes, sizeof(bytes), 50), TAG, "PM1 write");
    uint8_t actual;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(pm, &reg, 1, &actual, 1, 50), TAG, "PM1 verify");
    return ((actual ^ value) & mask) ? ESP_ERR_INVALID_RESPONSE : ESP_OK;
}

i2c_master_dev_handle_t board_power(i2c_master_bus_handle_t bus)
{
    i2c_master_dev_handle_t pm;
    const i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = 0x6e,
        .scl_speed_hz    = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &device, &pm));
    // The first transaction can wake a sleeping PM1. GPIO2 switches the LCD L3B rail.
    uint8_t reg = 0, id = 0;
    for (int i = 0; i < 3; ++i) {
        if (i2c_master_transmit_receive(pm, &reg, 1, &id, 1, 50) == ESP_OK) break;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    // L3B is switched from 3V3_L2. GPIO2 has a two-bit function and pull
    // selector, but a single-bit output latch, direction and open-drain flag.
    const uint8_t g2 = BIT(2), g2_field = 3u << 4;
    ESP_ERROR_CHECK(pm_update(pm, 0x06, BIT(1) | BIT(2) | BIT(3), BIT(1) | BIT(2)));
    ESP_ERROR_CHECK(pm_update(pm, 0x11, g2, g2));       // preload high
    ESP_ERROR_CHECK(pm_update(pm, 0x16, g2_field, 0));  // GPIO function
    ESP_ERROR_CHECK(pm_update(pm, 0x14, g2_field, 0));  // no pull
    ESP_ERROR_CHECK(pm_update(pm, 0x13, g2, 0));        // push-pull
    ESP_ERROR_CHECK(pm_update(pm, 0x10, g2, g2));       // output
    vTaskDelay(pdMS_TO_TICKS(100));
    reg = 0x12;
    uint8_t inputs;
    ESP_ERROR_CHECK(i2c_master_transmit_receive(pm, &reg, 1, &inputs, 1, 50));
    // EXT_5V is an input. PM1 G0 reads CHG_STAT, G3 gates the speaker PA.
    ESP_ERROR_CHECK(pm_update(pm, 0x11, BIT(3), 0));
    ESP_ERROR_CHECK(pm_update(pm, 0x16, 0xc3, 0));
    ESP_ERROR_CHECK(pm_update(pm, 0x13, BIT(3), 0));
    ESP_ERROR_CHECK(pm_update(pm, 0x10, BIT(0) | BIT(3), BIT(3)));
    ESP_ERROR_CHECK(pm_update(pm, 0x14, 3, 1));
    return pm;
}
