#pragma once

#include "model/charger.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"

void hat_start(i2c_master_dev_handle_t pm, Charger limits, TickType_t epoch);
void hat_poll(Model *model);
