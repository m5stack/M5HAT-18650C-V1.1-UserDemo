#include "ui/state.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include "ui/input.h"
#include <math.h>

void ui_tick(void)
{
    uint32_t elapsed = ui.model->now - ui.last;
    if (ui.slide.stage != SLIDE_IDLE &&
        (ui.rotating || ui.slide.portrait != ui.model->portrait || ui.model->motion.sleeping || elapsed > 150 ||
         ui.model->status >= LOW_CELL || ui.model->first_use)) {
        ui.slide.stage = SLIDE_IDLE;
        ui.menu_at     = ui.model->now - MENU_MS;
    }
    if (ui.model->now >= BOOT_MS) ui.skip_boot = true;
    if (ui.blocked_until && (int32_t)(ui.model->now - ui.blocked_until) >= 0) ui.blocked_until = 0;
    if (ui.model->motion.sleeping) {
        ui.system_detail = false;
        ui.confirm_otg   = false;
    }
    if (ui.last_portrait != ui.model->portrait) {
        ui.last_portrait = ui.model->portrait;
        ui.rotated_at    = ui.model->now;
        ui.rotating      = ui.last != 0 && !ui.model->motion.sleeping;
    }
    if (ui.rotating && ui.model->now - ui.rotated_at >= 160) ui.rotating = false;
    if (ui.model->prefs.rotate && ui.model->motion.tracking && ui.model->motion.candidate != ui.model->portrait &&
        ui.model->now - ui.model->motion.since >= 200 && ui.model->now - ui.model->motion.last <= 120) {
        ui.slide.stage = SLIDE_IDLE;
        ui.menu_at     = ui.model->now - MENU_MS;
    }
    ui.model->animate = ui.held || ui.rotating || ui.slide.stage != SLIDE_IDLE || ui.model->now - ui.moved < 500 ||
                        ui.model->now - ui.menu_at < 500 || ui.target % PAGES == TREND ||
                        (ui.target % PAGES == CELLS && ui.option[CELLS] == 6) || ui.model->pending ||
                        ui.model->status >= LOW_CELL || (ui.model->status == CHARGE && ui.target % PAGES == MONITOR) ||
                        ui.model->now - ui.roll_at < 350 || ui.model->first_use;
    if (ui.held) ui.model->motion.activity = ui.model->now;
    if (ui.model->live.valid) {
        float amount = ui.have_reading ? 1 - expf(-(float)elapsed / 52) : 1;
        for (int k = 0; k < 3; k++) {
            float target = ui_value(ui.model->filtered, k);
            ui.shown[k] += (target - ui.shown[k]) * amount;
        }
    }
    ui.have_reading = ui.model->live.valid;
    ui.pulse += ((ui.model->status == CHARGE ? 1.f : 0.f) - ui.pulse) * (1 - expf(-(float)elapsed / 95));
    if (ui.target % PAGES == CELLS && ui.option[CELLS] == 6)
        ui.flow = fmodf(ui.flow + elapsed * (0.00052f + fminf(fabsf(ui.model->live.ma), 1600) * 0.000001f), 1.f);
    for (int i = 0; i < 2; i++) {
        bool pressed = ui.held == i + 1 || ui.chord || (ui.chord_at && ui.model->now - ui.chord_at < 130);
        float factor = 1 - expf(-(float)(ui.model->now - ui.last) / (pressed ? 24.f : 62.f));
        ui.key_depth[i] += ((pressed ? 1.f : 0.f) - ui.key_depth[i]) * factor;
    }
    ui_track_charger(elapsed);
    if (ui.wrapping && ui.model->now - ui.wrap_at >= 200) ui.wrapping = false;
    ui.row_y += (ui.row - ui.row_y) * (1 - expf(-(float)elapsed / 55));
    ui_input_tick();
    float t     = ui_ease((ui.model->now - ui.moved) / (float)ui.theme.duration);
    ui.position = ui.origin + (ui.target - ui.origin) * t;
    if (t == 1) {
        ui.target %= PAGES;
        ui.position = ui.origin = ui.target;
    }
    if (ui.previous != ui.model->status) {
        ui.previous = ui.model->status;
        ui.changed  = ui.model->now;
    }
    ui.flash     = 1 - ui_ease((ui.model->now - ui.changed) / 330.f);
    Color target = ui.theme.out;
    if (ui.model->status == IDLE) target = ui.theme.muted;
    if (ui.model->status == COMPLETE || ui.model->status == LIMIT_REACHED || ui.model->status == CHARGE)
        target = ui.theme.in;
    if (ui.model->status >= LOW_CELL) target = ui.model->status == LOW_CELL ? ui.theme.warn : ui.theme.bad;
    ui.accent  = !ui.last || !ui.flash ? target : ui_mix(ui.accent, target, 1 - expf(-(float)elapsed / 80));
    float goal = ui.model->live.valid ? ui.model->soc / 100 : 0;
    if (!ui.model->live.valid)
        ui.level = 0;
    else if (!ui.skip_boot && ui.model->now < 900)
        ui.level = goal * ui_ease(((float)ui.model->now - 300) / 600.f);
    else
        ui.level += (goal - ui.level) * (1 - expf(-(float)(ui.model->now - ui.last) / 105));
    int percent = lroundf(ui.model->soc);
    if (percent != ui.percent) {
        ui.previous_percent = ui.percent;
        ui.percent          = percent;
        ui.roll_at          = ui.model->now;
    }
    ui.last = ui.model->now;
    lv_obj_invalidate(lv_screen_active());
}
