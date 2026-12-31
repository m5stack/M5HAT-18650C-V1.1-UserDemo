#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include "ui/settings.h"
#include "ui/transitions.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const Theme themes[] = {
    {0x050b13, 0x111e2c, 0x263848, 0xf4faff, 0xa1bbce, 0x41d4ff, 0x45f3ad, 0xffbd45, 0xff6564, 240},
    {0x100e0b, 0x241f18, 0x40362a, 0xfff6e8, 0xc7bba7, 0xffa133, 0xa0ed62, 0xffce4d, 0xff665b, 245},
    {0xf2f5f6, 0xe0e7ec, 0xc0cfd9, 0x0b1a2c, 0x41576b, 0x174bcc, 0x007554, 0x9d4b00, 0xc62a31, 220}};

UiState ui = {.visibility = 1};

static void page(int index)
{
    float delta    = ui.slide.horizontal && ui.slide.stage != SLIDE_IDLE ? 0 : index - ui.position;
    ui.offset      = lroundf(delta * ui.width);
    float distance = fabsf(delta);
    float layout   = ui_ease((ui.model->now - ui.layout_at) / 320.f);
    ui.lift        = lroundf(10 * (1 - layout) + 5 * distance);
    ui.visibility  = (1 - 0.62f * distance) * (0.35f + 0.65f * layout);
    switch (index % PAGES) {
        case MONITOR:
            ui_meter(1);
            break;
        case TREND:
            ui_trend();
            break;
        case TOTALS:
            ui_totals();
            break;
        case CELLS:
            ui_cells();
            break;
        case LAB:
            ui_analyzer();
            break;
    }
    ui.lift       = 0;
    ui.visibility = 1;
}

static void draw_content(lv_event_t *event)
{
    ui.layer    = lv_event_get_layer(event);
    ui.offset   = 0;
    ui.portrait = ui.model->portrait;
    ui.width    = ui.portrait ? HEIGHT : WIDTH;
    ui.height   = ui.portrait ? WIDTH : HEIGHT;
    if (ui_menu_cached()) return;
    ui_box(0, 0, ui.width, ui.height, 0, ui.theme.bg);
    if (!ui.skip_boot && ui.model->now < BOOT_MS) {
        float reveal = ui_ease(((float)ui.model->now - (BOOT_MS - 600)) / 600);
        ui_boot_title(reveal);
        if (ui.style == 0)
            ui_meter(reveal);
        else {
            ui.offset = -lroundf(ui.width * reveal);
            ui_battery(ui.portrait ? 67 : 41, ui.portrait ? 120 : 67, ui.level);
            ui.offset += ui.width;
            ui_meter(1);
        }
        return;
    }
    if (ui.model->first_use) {
        ui_guide_panel();
        ui_footer();
        return;
    }
    float menu = ui_menu_progress();
    if (ui.slide.horizontal && ui.slide.stage != SLIDE_IDLE) {
        page(ui.slide.stage == SLIDE_SOURCE ? ui.slide.from : ui.slide.to);
        ui.offset = 0;
        ui_footer();
        return;
    }
    if (ui.slide.stage == SLIDE_SOURCE) menu = ui.settings ? 0 : 1;
    if (ui.slide.stage == SLIDE_TARGET) menu = ui.settings ? 1 : 0;
    if (menu < 1) {
        int first = (int)floorf(ui.position);
        page(first);
        if (ui.position > first) page(first + 1);
    }
    if (menu > 0) {
        ui.offset = 0;
        ui.lift   = lroundf(ui.height * (1 - menu));
        if (ui.lift) ui_box(0, 0, ui.width, ui.height, 0, ui.theme.bg);
        ui_settings();
        ui.lift = 0;
    }
    ui.offset = 0;
    ui_footer();
    if (!ui.settings && ui.model->status >= LOW_CELL) {
        Color border = ui_mix(ui.theme.bg, ui.accent, 0.45f + 0.35f * sinf((ui.model->now % 800) * 0.007854f));
        ui_box(0, 0, ui.width, 2, 0, border);
        ui_box(0, ui.height - 2, ui.width, 2, 0, border);
        ui_box(0, 0, 2, ui.height, 0, border);
        ui_box(ui.width - 2, 0, 2, ui.height, 0, border);
    }
}

static void draw(lv_event_t *event)
{
    draw_content(event);
    const Motion *m = &ui.model->motion;
    float fade      = 0;
    if (ui.model->prefs.rotate && m->tracking && m->candidate != ui.portrait && ui.model->now - m->last <= 120)
        fade = ui_ease(((float)(ui.model->now - m->since) - 200) / 120);
    if (ui.rotating) fade = fmaxf(fade, 1 - ui_ease((ui.model->now - ui.rotated_at) / 160.f));
    if (fade <= 0 || ui_menu_cached()) return;
    lv_draw_rect_dsc_t veil;
    lv_draw_rect_dsc_init(&veil);
    veil.bg_color    = lv_color_hex(ui.theme.bg);
    veil.bg_opa      = lroundf(255 * fade);
    lv_area_t bounds = {0, 0, ui.width - 1, ui.height - 1};
    lv_draw_rect(ui.layer, &veil, &bounds);
}

void ui_style(int style)
{
    if ((unsigned)style >= sizeof(themes) / sizeof(themes[0])) style = 0;
    ui.slide.stage = SLIDE_IDLE;
    ui.theme       = themes[style];
    ui.style       = style;
}

void ui_init(Model *m, int style)
{
    uint16_t *pixels = ui.slide.pixels;
    memset(&ui, 0, sizeof(ui));
    ui.slide.pixels = pixels;
    ui.model        = m;
    ui.visibility   = 1;
    ui.menu_at      = ui.model->now - MENU_MS;
    if (!ui.slide.pixels) ui.slide.pixels = malloc(2 * WIDTH * HEIGHT * sizeof(uint16_t));
    ui.window        = 1;
    ui.guide_mah     = (unsigned)m->capacity;
    ui.last_portrait = m->portrait;
    ui_style(style);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_event_cb(screen, draw);
    lv_obj_add_event_cb(screen, draw, LV_EVENT_DRAW_MAIN, NULL);
}
