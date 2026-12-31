#pragma once

#include "model/types.h"
#include "driver/i2c_master.h"

void alerts_init(i2c_master_bus_handle_t bus, i2c_master_dev_handle_t pm);
void alerts_tick(Model *model);
