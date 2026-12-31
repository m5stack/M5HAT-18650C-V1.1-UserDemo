#pragma once

#include "hat/power.h"
#include "freertos/queue.h"

typedef struct {
    HatPower power;
    QueueHandle_t commands, readings;
    TickType_t sample_epoch;
} HatWorker;

void power_task(void *arg);
