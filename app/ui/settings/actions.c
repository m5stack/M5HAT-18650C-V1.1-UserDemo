#include "ui/state.h"
#include "ui/settings.h"
#include "ui/input.h"
#include <math.h>

void ui_menu_action(void)
{
    if (ui.system_menu) {
        ui.system_detail    = true;
        ui.model->operation = OP_IDLE;
        return;
    }
    if (ui.plot_menu) {
        if (ui.row == 0)
            ui.window = (ui.window + 1) % WINDOWS;
        else if (ui.row == 1)
            ui.smooth = !ui.smooth;
        else {
            if (ui.row == 2) ui_pause_plot();
            ui_menu_toggle();
        }
        return;
    }
    if (ui.extra_menu) {
        Options *o = &ui.model->prefs.options;
        if (ui.row == 0)
            o->timeout = (o->timeout + 1) % 5;
        else if (ui.row <= 3)
            o->sounds ^= 1u << (ui.row - 1);
        else if (ui.row == 4) {
            ui.extra_menu  = false;
            ui.system_menu = true;
            ui.row = ui.row_y = 0;
            return;
        } else {
            ui.extra_menu = false;
            ui.row = ui.row_y = 6;
            return;
        }
        ui.model->save_prefs = true;
        return;
    }
    if (ui.cal_menu) {
        if (ui.row == CAL_BACK) {
            ui.cal_menu = false;
            ui.row      = 5;
            ui.row_y    = 5;
            return;
        }
        ui.cal_edit                     = true;
        ui.step                         = 1;
        ui.model->calibration_run.state = CAL_IDLE;
        if (ui.row == CAL_VOLTAGE) ui.reference = lroundf(fminf(4250, fmaxf(3000, ui.model->live.volts * 1000)));
        if (ui.row == CAL_CURRENT) ui.reference = lroundf(fminf(2000, fmaxf(100, ui.model->live.ma)));
        if (ui.row == CAL_RESISTANCE) ui.reference = lroundf(ui.model->calibration.resistance_mohm);
        return;
    }
    if (ui.charging_menu) {
        ui.model->result_at = 0;
        ui.blocked_until    = 0;
        if (ui.row == 6) {
            ui.charging_menu = false;
            ui.row           = 1;
            ui.row_y         = 1;
        } else if (ui.row == 5) {
            Preset next = (ui.model->prefs.options.preset + 1) % 4;
            if (!charger_preset(ui.model, next))
                ui.blocked_until = ui.model->now + 1500;
            else
                ui.blocked_until = 0;
        } else if (ui.row == 4) {
            profile_capacity(ui.model, ui.model->capacity >= 4000 ? 1000 : ui.model->capacity + 100);
        } else if (ui.model->hardware && ui.row == 3 && !ui.model->charger.otg) {
            if (!ui.model->charger_online || ui.model->usb || ui.model->charger.enabled || ui.model->pending ||
                !ui.model->live.valid)
                ui.blocked_until = ui.model->now + 1500;
            else
                ui.confirm_otg = true;
        } else if (!charger_change(ui.model, ui.row)) {
            ui.blocked_until = ui.model->now + 1400;
        }
        if (!ui.blocked_until && ui.charging_menu && !ui.confirm_otg && !ui.model->pending) {
            ui.model->result    = POWER_OK;
            ui.model->result_at = ui.model->now;
        }
        return;
    }
    Preferences *p = &ui.model->prefs;
    switch (ui.row) {
        case 0:
            p->chinese = !p->chinese;
            break;
        case 1:
            ui.charging_menu    = true;
            ui.model->result_at = 0;
            ui.row              = 0;
            ui.row_y            = 0;
            ui.blocked_until    = 0;
            return;
        case 2:
            p->rotate = !p->rotate;
            break;
        case 3:
            p->light = (p->light + 1) % 3;
            break;
        case 4:
            ui.volume_edit = true;
            ui.volume_idle = ui.model->now;
            ui.volume_bar  = p->volume;
            return;
        case 5:
            ui.cal_menu = true;
            ui.row      = 0;
            ui.row_y    = 0;
            return;
        default:
            ui.extra_menu = true;
            ui.row = ui.row_y = 0;
            return;
    }
    ui.model->save_prefs = true;
}
