#pragma once

#include "driver/i2c_master.h"

i2c_master_bus_handle_t board_bus_init(void);
i2c_master_dev_handle_t board_power(i2c_master_bus_handle_t bus);
