#pragma once

#include "model/types.h"
#include "driver/i2c_master.h"

void init_imu(i2c_master_bus_handle_t bus);
void update_orientation(Model *m, i2c_master_bus_handle_t bus);
