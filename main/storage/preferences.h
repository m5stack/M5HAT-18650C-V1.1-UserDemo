#pragma once

#include "model/types.h"

bool factory_reset(bool request);
void load_preferences(Model *m);
void save_preferences(Model *m);
void save_calibration(Model *m);
