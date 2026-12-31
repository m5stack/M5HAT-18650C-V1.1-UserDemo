#pragma once

#include "driver/i2c_master.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define INA_ADDR 0x41
#define AW_ADDR  0x6a

bool read_bytes(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *out, size_t n);
