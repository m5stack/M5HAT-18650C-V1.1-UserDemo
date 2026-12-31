#include "ui/state.h"
#include "ui/draw.h"
#include "ui/transitions.h"
#include <math.h>
#include <string.h>

float ui_menu_progress(void)
{
    float t = ui_ease((ui.model->now - ui.menu_at) / (float)MENU_MS);
    return ui.menu_from + ((ui.settings ? 1.f : 0.f) - ui.menu_from) * t;
}

bool ui_menu_cached(void)
{
    return ui.slide.stage == SLIDE_MOVING;
}

void ui_compose_menu(uint16_t *pixels)
{
    if (ui.slide.stage == SLIDE_IDLE) return;
    int rows            = ui.height - KEY_STRIP;
    size_t row_bytes    = ui.width * sizeof(*pixels);
    uint16_t *page_body = ui.slide.pixels;
    uint16_t *menu_body = ui.slide.pixels + ui.width * rows;
    uint16_t *key_strip = menu_body + ui.width * rows;
    if (ui.slide.stage == SLIDE_SOURCE) {
        memcpy(ui.slide.horizontal || ui.settings ? page_body : menu_body, pixels, rows * row_bytes);
        ui.slide.stage = SLIDE_TARGET;
        return;
    }
    if (ui.slide.stage == SLIDE_TARGET) {
        memcpy(ui.slide.horizontal || ui.settings ? menu_body : page_body, pixels, rows * row_bytes);
        memcpy(key_strip, pixels + ui.width * rows, KEY_STRIP * row_bytes);
        ui.slide.start = ui.model->now;
        ui.slide.stage = SLIDE_MOVING;
    }
    int duration = ui.slide.horizontal ? ui.theme.duration : MENU_MS;
    float t      = ui_ease((ui.model->now - ui.slide.start + 17) / (float)duration);
    if (ui.slide.horizontal) {
        int incoming  = lroundf(ui.width * t);
        int remaining = ui.width - incoming;
        for (int row = 0; row < rows; ++row) {
            int pos = row * ui.width;
            memcpy(pixels + pos, page_body + pos + incoming, remaining * sizeof(*pixels));
            memcpy(pixels + pos + remaining, menu_body + pos, incoming * sizeof(*pixels));
        }
    } else {
        int shown = lroundf(rows * (ui.settings ? t : 1.f - t));
        int split = rows - shown;
        memcpy(pixels, page_body, split * row_bytes);
        memcpy(pixels + split * ui.width, menu_body, shown * row_bytes);
    }
    memcpy(pixels + ui.width * rows, key_strip, KEY_STRIP * row_bytes);
    if (t >= 1) {
        ui.slide.stage = SLIDE_IDLE;
        ui.menu_at     = ui.model->now - MENU_MS;
    }
}

void ui_navigate(int target)
{
    if (ui.slide.pixels && ui.model->status < LOW_CELL && !ui.settings && target % PAGES != ui.target % PAGES) {
        ui.slide.from       = ui.target % PAGES;
        ui.slide.to         = target % PAGES;
        ui.slide.portrait   = ui.model->portrait;
        ui.slide.horizontal = true;
        ui.slide.stage      = SLIDE_SOURCE;
        ui.origin = ui.position = ui.target = ui.slide.to;
        ui.moved                            = ui.model->now - ui.theme.duration;
        return;
    }
    ui.origin = ui.position;
    ui.moved  = ui.model->now;
    ui.target = target;
}
