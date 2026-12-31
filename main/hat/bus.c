#include "hat/bus.h"

bool read_bytes(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *out, size_t n)
{
    return i2c_master_transmit_receive(dev, &reg, 1, out, n, 15) == ESP_OK;
}
