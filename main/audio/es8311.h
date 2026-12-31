#pragma once

#include <stdbool.h>
#include "driver/i2c_master.h"

bool amplifier(i2c_master_dev_handle_t pm, bool enable);
bool codec_setup(i2c_master_dev_handle_t codec);
