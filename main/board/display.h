#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"

void init_backlight(void);
void init_screen(bool portrait);
void orient(bool portrait, bool flipped);
void display_refresh(void);
void display_brightness(float brightness, TickType_t epoch);
