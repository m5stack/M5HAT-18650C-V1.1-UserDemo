#pragma once

#include "model/types.h"

void model_measure(Model *m, uint32_t now, Sample sample, Status status);
void integrate_sample(Model *m, uint32_t now);
