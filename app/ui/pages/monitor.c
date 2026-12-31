#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>

static void monitor_info(void)
{
    int x = ui.portrait ? 67 : 82, y = ui.portrait ? 136 : 96;
    int minutes = ui.model->analysis.eta_minutes;
    if (ui.model->status >= LOW_CELL) {
        ui_text(x, y, CENTER, 14, ui.accent, LV_SYMBOL_WARNING);
    } else if (ui.model->status == OTG_OUT) {
        ui_text(x, y, CENTER, 12, ui.accent, TR("Set 5.05 V", "目标 5.05 V"));
    } else if (ui.model->status == COMPLETE || ui.model->status == LIMIT_REACHED) {
        unsigned sec = ui.model->record.report.elapsed_ms / 1000;
        if (sec && sec < 60)
            ui_text(x, y, CENTER, 12, ui.theme.in, LV_SYMBOL_OK " %us", sec);
        else if (sec)
            ui_text(x, y, CENTER, 12, ui.theme.in, LV_SYMBOL_OK " %02u:%02u", sec / 3600, sec / 60 % 60);
    } else if (minutes) {
        const char *icon = ui.model->status == CHARGE ? LV_SYMBOL_CHARGE : LV_SYMBOL_BATTERY_2;
        if (minutes >= 6000)
            ui_text(x, y, CENTER, 12, ui.accent, "%s %dh", icon, minutes / 60);
        else
            ui_text(x, y, CENTER, 12, ui.accent, "%s %02d:%02d", icon, minutes / 60, minutes % 60);
    } else if (ui.model->analysis.phase == PHASE_CV) {
        ui_text(x, y, CENTER, 12, ui.theme.in, TR("Taper", "收尾"));
    } else if (ui.model->status == CHARGE) {
        ui_text(x, y, CENTER, 12, ui.theme.in, "%.2f V", ui.model->charger.voltage_mv / 1000.f);
    }
}

void ui_meter(float reveal)
{
    Color battery_color = ui_cell_ink(ui.model->soc, ui.accent);
    int dy              = lroundf(10 * (1 - reveal));
    int selected        = (1 + ui.option[MONITOR]) % 3;
    if (ui.model->status == OTG_OUT) selected = ui.option[MONITOR] == 0 ? 2 : ui.option[MONITOR] - 1;
    int second = (selected + 2) % 3, third = (selected + 1) % 3;
    int shift   = lroundf(3 * (1 - ui_ease((ui.model->now - ui.switched) / 190.f)));
    float enter = ui_ease((reveal - 0.35f) / 0.65f);
    if (enter > 0) {
        int slide_x = lroundf((1 - enter) * ui.width);
        ui.offset += slide_x;
        ui_header(TR("HAT 18650C", "18650C 电池"));
        ui.offset -= slide_x;
    }
    if (ui.style == 0 && reveal >= 1) monitor_info();
    if (ui.portrait) {
        if (ui.style == 0)
            ui_gauge(reveal);
        else {
            if (ui.model->live.valid)
                ui_text(67, 72, CENTER, 32, battery_color, "%.0f%%", 100 * ui.level);
            else
                ui_text(67, 72, CENTER, 28, ui.accent, "--");
            if (ui.style == 1) {
                for (int i = 0; i < 15; i++)
                    ui_box(8 + 8 * i, 99, 6, 16, 2, i < lroundf(15 * ui.level) ? battery_color : ui.theme.rail);
            } else {
                ui_box(8, 103, 119, 8, 4, ui.theme.rail);
                ui_box(8, 103, lroundf(119 * ui.level), 8, 4, battery_color);
                ui_box(6 + lroundf(115 * ui.level), 99, 7, 16, 3, ui.theme.text);
            }
        }
        if (enter > 0) {
            int slide_x = lroundf((1 - enter) * 135);
            ui.offset += slide_x;
            ui_reading(selected, 98, 158 + shift, 24, ui.theme.text);
            ui_box(10, 173, 115, 1, 0, ui.theme.rail);
            ui_reading(second, 98, 185, 20, ui.accent);
            ui_reading(third, 98, 207, 20, ui.theme.text);
            ui.offset -= slide_x;
        }
    } else if (ui.style == 0) {
        ui_gauge(reveal);
        if (!enter) return;
        ui.offset += lroundf(132 * (1 - enter));
        int size = selected == 0 ? 24 : 28;
        ui_reading(selected, 201, 41 + shift, size, ui.theme.text);
        ui_box(119, 59, 109, 1, 0, ui.theme.rail);
        ui_reading(second, 201, 74, 20, ui.accent);
        ui_reading(third, 201, 98, 20, ui.theme.text);
        ui.offset -= lroundf(132 * (1 - enter));
    } else {
        int digits = lroundf(100 * ui.level);
        if (ui.model->live.valid)
            ui_text(10, 42 + dy, LEFT, 28, battery_color, "%d%%", digits);
        else
            ui_text(10, 48, LEFT, 28, ui.accent, "--");
        ui_reading(selected, 201, 42 + dy + shift, 24, ui.theme.text);
        if (ui.style == 1) {
            for (int i = 0; i < 22; i++) {
                ui_box(10 + i * 10, 62, 8, 14, 2, i < lroundf(22 * ui.level) ? battery_color : ui.theme.rail);
            }
            ui_box(231, 65, 3, 8, 1, ui.theme.muted);
        } else {
            ui_box(10, 65, 220, 7, 4, ui.theme.rail);
            ui_box(10, 65, lroundf(220 * ui.level), 7, 4, battery_color);
            ui_box(8 + lroundf(216 * ui.level), 61, 7, 15, 2, ui.theme.text);
        }
        ui_reading(second, 84, 95, 20, ui.theme.text);
        ui_box(118, 84, 1, 23, 0, ui.theme.rail);
        ui_reading(third, 201, 95, 20, ui.theme.text);
    }
}
