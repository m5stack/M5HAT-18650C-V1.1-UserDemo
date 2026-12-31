#include "ui/state.h"
#include "ui/settings.h"
#include "ui/input.h"
#include "ui/transitions.h"
#include <math.h>
#include <string.h>

static void lab_action(void)
{
    bool ok = true;
    switch (ui.option[LAB]) {
        case TEST:
            ok = test_toggle(ui.model);
            break;
        case REPORTS:
            ui.report = report_find(ui.model, ui.report + 1, -1) ? ui.report + 1 : 0;
            break;
        case COMPARE:
            ui.compare_kind ^= 1;
            break;
        case PROFILE:
            ok = profile_next(ui.model);
            if (ok) ui.report = 0;
            break;
        default:
            ui_menu_toggle();
            return;
    }
    ui.switched      = ui.model->now;
    ui.blocked_until = ok ? 0 : ui.model->now + 1700;
    if (!ok) ui.model->event_tone = TONE_ERROR;
}

static void finish_volume_press(void)
{
    if (ui.model->prefs.volume != ui.volume_start) ui.model->save_prefs = true;
    ui.volume_idle = ui.model->now;
}

void ui_cancel_keys(void)
{
    if (ui.volume_edit && ui.held) finish_volume_press();
    ui.held  = 0;
    ui.chord = false;
}

void ui_menu_toggle(void)
{
    ui.wrapping  = false;
    ui.menu_from = ui_menu_progress();
    if (ui.slide.pixels && ui.slide.stage == SLIDE_IDLE && !ui.system_menu && !ui.paused &&
        ui.model->status < LOW_CELL && ui.menu_from == (ui.settings ? 1.f : 0.f)) {
        ui.slide.portrait   = ui.model->portrait;
        ui.slide.horizontal = false;
        ui.slide.stage      = SLIDE_SOURCE;
    }
    ui.confirm_otg   = false;
    ui.blocked_until = 0;
    ui.system_menu = ui.system_detail = false;
    ui.settings                       = !ui.settings;
    if (ui.settings) {
        ui.row = ui.row_y = 0;
        ui.charging_menu = ui.extra_menu = ui.cal_menu = false;
        ui.plot_menu                                   = ui.target % PAGES == TREND;
    }
    ui.menu_at = ui.model->now;
}

void ui_pause_plot(void)
{
    if (ui.paused) {
        ui.paused      = false;
        ui.trend.valid = 0;
        return;
    }
    ui.frozen        = ui.model->traces[ui.window];
    ui.frozen_target = ui.model->charger.voltage_mv;
    ui.cursor        = ui.frozen.count - 1;
    if (ui.cursor < 0) return;
    ui.paused = true;
}

static void adjust_volume(int delta, Tone feedback)
{
    int value = ui.model->prefs.volume + delta;
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    if (value == ui.model->prefs.volume) return;
    ui.model->prefs.volume = value;
    if (feedback != TONE_NONE || ui.model->now - ui.preview_at >= 200 || value == 100 || value == 0) {
        ui.model->key_tone = feedback == TONE_NONE ? TONE_TAP : feedback;
        ui.preview_at      = ui.model->now;
    }
}

void ui_key(int key, bool down)
{
    if (key != 1 && key != 2) return;
    if (down) {
        // A new press acts on the destination immediately, even mid-slide.
        if (ui.slide.stage != SLIDE_IDLE) {
            ui.slide.stage = SLIDE_IDLE;
            ui.menu_at     = ui.model->now - MENU_MS;
        }
        ui.model->motion.activity = ui.model->now;
        if (ui.model->motion.sleeping) return;
    } else {
        ui.released[key - 1] = ui.model->now;
        ui.chord             = false;
    }
    if (down && ui.held && ui.held != key && !ui.consumed) {
        ui.chord    = true;
        ui.chord_at = ui.model->now;
        if (ui.system_detail || ui.confirm_otg) {
            ui.consumed = true;
            return;
        }
        if (!ui.settings && ui.target % PAGES == TREND) {
            ui_pause_plot();
            ui.consumed        = true;
            ui.model->key_tone = TONE_TAP;
            return;
        }
    }
    if (ui.cal_edit && down && ui.held && ui.held != key && !ui.consumed && ui_cal_adjustable() &&
        ui.model->calibration_run.state == CAL_IDLE) {
        ui.step            = ui.step == 100 ? 1 : ui.step * 10;
        ui.consumed        = true;
        ui.model->key_tone = TONE_TAP;
        return;
    }
    if (ui.volume_edit) {
        if (down && ui.held && ui.held != key) {
            ui_cancel_keys();
            ui.volume_edit     = false;
            ui.model->key_tone = TONE_TAP;
        } else if (down && !ui.held) {
            ui.held    = key;
            ui.pressed = ui.model->motion.activity = ui.model->now;
            ui.consumed                            = false;
            ui.volume_start                        = ui.model->prefs.volume;
            ui.repeat_at                           = ui.model->now + 350;
        } else if (!down && ui.held == key) {
            if (!ui.consumed) adjust_volume(key == 1 ? -1 : 1, TONE_TAP);
            ui_cancel_keys();
        }
        return;
    }
    if (down) {
        if (ui.held) return;
        ui.model->motion.activity = ui.model->now;
        ui.skip_boot              = true;
        ui.pressed                = ui.model->now;
        ui.held                   = key;
        ui.consumed               = false;
        ui.repeat_at              = ui.model->now + 350;
    } else if (ui.held == key) {
        ui.held = 0;
        if (ui.consumed) return;
        ui.model->key_tone = TONE_TAP;
        int selected       = ui.target % PAGES;
        if (ui.model->first_use) {
            if (key == 1)
                ui.guide = (ui.guide + 1) % 3;
            else if (!ui.guide)
                ui.model->prefs.chinese = !ui.model->prefs.chinese;
            else if (ui.guide == 1)
                ui.guide_mah = ui.guide_mah >= 4000 ? 1000 : ui.guide_mah + 100;
            return;
        }
        if (ui.system_detail) {
            if (ui.model->operation != OP_PENDING) ui.system_detail = false;
            return;
        }
        if (ui.paused) {
            ui.cursor = LV_CLAMP(0, ui.cursor + (key == 1 ? -1 : 1), ui.frozen.count - 1);
            return;
        }
        if (ui.settings) {
            if (ui.charging_menu && ui.model->starting_otg) {
                if (key == 2) charger_change(ui.model, 3);
                return;
            }
            if (ui.cal_edit) {
                if (ui.model->calibration_run.state != CAL_IDLE || !ui_cal_adjustable()) {
                    if (key == 1 || ui.model->calibration_run.state != CAL_IDLE) {
                        ui.model->calibration_run.state = CAL_IDLE;
                        ui.cal_edit                     = false;
                    }
                } else {
                    int low  = ui.row == CAL_VOLTAGE ? 3000 : ui.row == CAL_CURRENT ? 100 : 0;
                    int high = ui.row == CAL_VOLTAGE ? 4250 : ui.row == CAL_CURRENT ? 2000 : 300;
                    ui.reference += key == 1 ? -ui.step : ui.step;
                    if (ui.reference < low) ui.reference = low;
                    if (ui.reference > high) ui.reference = high;
                }
                return;
            }
            if (ui.confirm_otg) {
                if (key == 1) ui.confirm_otg = false;
                return;
            }
            if (key == 1) {
                int count = ui.system_menu ? SYS_COUNT : ui.plot_menu ? 4 : ui.cal_menu || ui.extra_menu ? 6 : 7;
                if (ui.charging_menu) {
                    ui.blocked_until    = 0;
                    ui.model->result_at = 0;
                }
                ui.row      = (ui.row + 1) % count;
                ui.wrapping = ui.row == 0;
                if (ui.wrapping) {
                    ui.wrap_at = ui.model->now;
                    ui.row_y   = 0;
                }
            } else {
                ui.wrapping = false;
                ui_menu_action();
                if (ui.blocked_until) ui.model->event_tone = TONE_ERROR;
            }
            return;
        }
        if (key == 1)
            ui_navigate(ui.target + 1);
        else {
            if (selected == TREND) memcpy(ui.graph_from, ui.graph_y, sizeof(ui.graph_y));
            int n = selected == LAB ? LAB_VIEWS : selected == CELLS ? CELL_VIEWS : selected == TOTALS ? 2 : 3;
            ui.option[selected] = (ui.option[selected] + 1) % n;
            ui.switched         = ui.model->now;
        }
    }
}

void ui_input_tick(void)
{
    if (ui.confirm_otg &&
        (!ui.model->charger_online || !ui.model->live.valid || ui.model->usb || ui.model->charger.enabled)) {
        ui.confirm_otg   = false;
        ui.consumed      = true;
        ui.blocked_until = ui.model->now + 1500;
    }
    if (ui.paused && ui.held) {
        if (!ui.chord && (int32_t)(ui.model->now - ui.repeat_at) >= 0) {
            int direction = ui.held == 1 ? -1 : 1;
            ui.cursor     = LV_CLAMP(0, ui.cursor + direction, ui.frozen.count - 1);
            ui.repeat_at  = ui.model->now + 60;
            ui.consumed   = true;
        }
    } else if (ui.volume_edit) {
        if (ui.held && (int32_t)(ui.model->now - ui.repeat_at) >= 0) {
            int steps = 1 + (ui.model->now - ui.repeat_at) / 36;
            ui.repeat_at += 36 * steps;
            adjust_volume(ui.held == 1 ? -steps : steps, ui.consumed ? TONE_NONE : TONE_HOLD);
            ui.consumed               = true;
            ui.model->motion.activity = ui.model->now;
        }
        ui.volume_bar += (ui.model->prefs.volume - ui.volume_bar) * (1 - expf(-(float)(ui.model->now - ui.last) / 42));
        if (!ui.held && ui.model->now - ui.volume_idle >= 3000) ui.volume_edit = false;
    } else if (ui.held && !ui.consumed && ui.model->now - ui.pressed >= HOLD_MS) {
        ui.model->key_tone = TONE_HOLD;
        if (ui.model->first_use) {
            if (ui.held == 1)
                ui.guide = 0;
            else if (ui.guide < 2)
                ui.guide++;
            else {
                profile_capacity(ui.model, ui.guide_mah);
                ui.model->first_use  = false;
                ui.model->save_prefs = true;
                ui.layout_at         = ui.model->now;
            }
        } else if (ui.system_detail) {
            if (ui.held == 2 && !ui.chord && ui.model->operation == OP_IDLE && reset_allowed(ui.model, ui.row)) {
                ui.model->request   = ui.row;
                ui.model->operation = OP_PENDING;
                ui.report           = 0;
            } else if (ui.model->operation != OP_PENDING)
                ui.system_detail = false;
        } else if (ui.cal_edit) {
            if (ui.held == 2 && ui.model->calibration_run.state == CAL_IDLE) {
                calibration_begin(ui.model, ui.row, ui.reference);
            } else {
                ui.model->calibration_run.state = CAL_IDLE;
                ui.cal_edit                     = false;
            }
        } else if (ui.confirm_otg) {
            ui.confirm_otg = false;
            if (ui.held == 2 && !ui.model->charger.otg && !charger_change(ui.model, 3))
                ui.blocked_until = ui.model->now + 1500;
        } else if (ui.settings)
            ui_menu_toggle();
        else if (ui.held == 1)
            ui_navigate((ui.target + PAGES / 2) / PAGES * PAGES);
        else if (ui.target % PAGES == TOTALS)
            model_clear(ui.model);
        else if (ui.target % PAGES == LAB)
            lab_action();
        else
            ui_menu_toggle();
        ui.consumed = true;
    }
}
