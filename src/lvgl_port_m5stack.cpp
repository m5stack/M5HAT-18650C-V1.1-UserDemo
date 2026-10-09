/*
 *SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 *SPDX-License-Identifier: MIT
 */

#include "lvgl_port_m5stack.hpp"

#include <Arduino.h>
#include <cstdlib>

namespace {
constexpr uint16_t kBufferLines   = 30;
constexpr uint32_t kMaxTickStepMs = 100;

M5GFX* g_gfx            = nullptr;
lv_display_t* g_display = nullptr;
uint32_t g_lastTick     = 0;

/** Flush one rendered LVGL area to the M5GFX panel. */
void flushCallback(lv_display_t* display, const lv_area_t* area, uint8_t* pixels)
{
    auto& gfx                 = *static_cast<M5GFX*>(lv_display_get_driver_data(display));
    const uint32_t width      = static_cast<uint32_t>(area->x2 - area->x1 + 1);
    const uint32_t height     = static_cast<uint32_t>(area->y2 - area->y1 + 1);
    const uint32_t pixelCount = width * height;

    gfx.startWrite();
    gfx.setAddrWindow(area->x1, area->y1, width, height);
    gfx.writePixels(reinterpret_cast<lgfx::rgb565_t*>(pixels), pixelCount);
    gfx.endWrite();
    lv_display_flush_ready(display);
}
}  // namespace

/** Initialize LVGL, its display driver, and the partial render buffer. */
void lvgl_port_init(M5GFX& gfx)
{
    g_gfx = &gfx;
    lv_init();

    g_display = lv_display_create(gfx.width(), gfx.height());
    lv_display_set_driver_data(g_display, g_gfx);
    lv_display_set_flush_cb(g_display, flushCallback);

    const size_t bufferBytes = static_cast<size_t>(gfx.width()) * kBufferLines * sizeof(lv_color_t);
    auto* buffer             = static_cast<uint8_t*>(malloc(bufferBytes));
    if (buffer == nullptr) {
        return;
    }
    lv_display_set_buffers(g_display, buffer, nullptr, bufferBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    g_lastTick = millis();
}

/** Advance the LVGL clock and process pending timers and redraws. */
void lvgl_port_handle()
{
    if (g_display == nullptr) {
        return;
    }

    const uint32_t now     = millis();
    const uint32_t elapsed = now - g_lastTick;
    g_lastTick             = now;
    lv_tick_inc(elapsed > kMaxTickStepMs ? kMaxTickStepMs : elapsed);
    lv_timer_handler();
}

/** Set one of the four M5GFX rotations and synchronize LVGL resolution. */
void lvgl_port_set_orientation(uint8_t rotation)
{
    if (g_gfx == nullptr || g_display == nullptr) {
        return;
    }

    // M5GFX rotation 0..3 covers all four physical directions. LVGL uses the
    // resulting size for clipping and flush areas, so no pixel transform is
    // needed in flushCallback.
    g_gfx->setRotation(rotation & 3U);
    lv_display_set_resolution(g_display, g_gfx->width(), g_gfx->height());
    lv_obj_invalidate(lv_screen_active());
}
