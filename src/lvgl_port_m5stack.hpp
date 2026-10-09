/*
 *SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 *SPDX-License-Identifier: MIT
 */

#ifndef HAT_LVGL_PORT_M5STACK_HPP
#define HAT_LVGL_PORT_M5STACK_HPP

#include <M5GFX.h>
#include <lvgl.h>

void lvgl_port_init(M5GFX& gfx);
void lvgl_port_handle();
// Change the physical panel orientation (0..3) and keep LVGL in sync.
void lvgl_port_set_orientation(uint8_t rotation);

#endif
