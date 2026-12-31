#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include "ui/settings.h"
#include <math.h>
#include <string.h>

// Match the blue front rocker and the lower right edge of the grey side switch.
// The moving highlight and hold meter are confined to the key being pressed.
static void rocker(int key, int center, int length, const char *tap, const char *hold)
{
    bool front        = key == 1;
    bool destination  = ui.slide.stage == SLIDE_TARGET;
    float depth       = destination ? 0 : ui.key_depth[key - 1];
    bool active       = ui.held == key && !ui.chord && !destination;
    uint32_t elapsed  = active ? ui.model->now - ui.pressed : 0;
    float progress    = fminf(1, elapsed / (float)HOLD_MS);
    uint32_t released = ui.model->now - ui.released[key - 1];
    int inset         = lroundf(depth * 2);
    if (!active && !destination && released >= 45 && released < 110 && ui.released[key - 1]) inset--;
    int x      = center - length / 2 + inset;
    int y      = ui.height - 19 + inset;
    int w      = length - 2 * inset;
    int h      = 17 - inset;
    Color base = front ? 0x0874e9 : 0x515e70;
    Color face = ui_mix(base, front ? 0x40c2ff : 0x93a3b9, depth);
    if (active && ui.consumed) face = ui_mix(face, ui.theme.in, 0.52f);
    bool disabled = !front && ui.settings && ui.charging_menu &&
                    (ui.model->pending || (!ui.model->charger_online && ui.row != 4 && ui.row != 6) ||
                     (ui.row == 5 && (ui.model->charger.otg || ui.model->charger.enabled)));
    if (disabled) face = ui_mix(face, ui.theme.bg, 0.63f);
    Color ink = 0xf6fbff;
    if (!ui.icons[key - 1] || strcmp(ui.icons[key - 1], tap)) {
        ui.icons[key - 1]   = tap;
        ui.icon_at[key - 1] = ui.model->now;
    }
    if (!destination) ink = ui_mix(face, ink, 0.35f + 0.65f * ui_ease((ui.model->now - ui.icon_at[key - 1]) / 130.f));
    ui_box(x - 2, y - 1, w + 4, h + 2, 9, front ? 0x06274a : 0x202934);
    ui_box(x, y, w, h, 8, ui_mix(face, 0x020817, 0.37f));
    ui_box(x, y, w, h - 2, 7, face);
    ui_box(x + 6, y + 1, w - 12, 1, 1, ui_mix(face, ink, 0.34f));
    int cy = y + (h - 1) / 2;
    if (ui.volume_edit || ui.paused) {
        ui_text(center, cy, CENTER, 12, ink, "%s", tap);
    } else if (elapsed >= 170) {
        ui_text(center, cy, CENTER, 12, ink, "%s", hold);
        int fill = lroundf((w - 12) * ui_ease(progress));
        ui_box(x + 6, ui.height - 4, fill, 2, 1, ink);
    } else {
        int gap   = front ? 13 : 10;
        int tap_x = center - gap;
        if (!strcmp(tap, LV_SYMBOL_DOWN)) {
            // A solid arrowhead and stem stay distinct from the B key checkmark.
            ui_box(tap_x - 1, cy - 5, 3, 6, 0, ink);
            for (int i = 0; i <= 5; ++i) ui_box(tap_x - 5 + i, cy + i, 11 - 2 * i, 1, 0, ink);
        } else {
            ui_text(tap_x, cy, CENTER, 12, ink, "%s", tap);
        }
        ui_box(center, cy - 4, 1, 8, 0, ui_mix(face, ink, 0.4f));
        ui_text(center + gap, cy - 1, CENTER, 12, ui_mix(ink, face, 0.18f), "%s", hold);
        ui_box(center + gap - 5, cy + 6, 10, 1, 0, ink);
    }
}

void ui_footer(void)
{
    static const char *actions[] = {LV_SYMBOL_LOOP, LV_SYMBOL_SHUFFLE, LV_SYMBOL_REFRESH, LV_SYMBOL_LIST,
                                    LV_SYMBOL_LIST};
    int selected                 = ui.target % PAGES;
    const char *hold_b           = selected == TOTALS ? LV_SYMBOL_TRASH : LV_SYMBOL_SETTINGS;
    if (selected == LAB) {
        const char *holds[] = {
            LV_SYMBOL_SETTINGS, LV_SYMBOL_SETTINGS, ui.model->lab.manual ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY,
            LV_SYMBOL_NEXT,     LV_SYMBOL_SHUFFLE,  LV_SYMBOL_NEXT};
        hold_b = holds[ui.option[LAB]];
    }
    int y = ui.height - 11;
    if (ui.model->first_use || ui.system_detail) {
        bool guide = ui.model->first_use;
        bool last  = guide && ui.guide == 2;
        bool reset =
            !guide && ui.row >= SYS_HISTORY && ui.model->operation == OP_IDLE && reset_allowed(ui.model, ui.row);
        const char *tap = guide ? (last ? LV_SYMBOL_LOOP : LV_SYMBOL_RIGHT) : LV_SYMBOL_LEFT;
        rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, tap, guide ? LV_SYMBOL_HOME : LV_SYMBOL_LEFT);
        rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54,
               guide ? (last       ? ""
                        : ui.guide ? LV_SYMBOL_PLUS
                                   : LV_SYMBOL_LOOP)
                     : LV_SYMBOL_LEFT,
               guide   ? (last ? LV_SYMBOL_OK : LV_SYMBOL_RIGHT)
               : reset ? LV_SYMBOL_TRASH
                       : LV_SYMBOL_LEFT);
        return;
    }
    if (ui.paused && !ui.settings) {
        ui_text(14, y, CENTER, 12, ui.theme.in, LV_SYMBOL_PAUSE);
        rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, LV_SYMBOL_LEFT, "");
        rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54, LV_SYMBOL_RIGHT, "");
        return;
    }
    if (ui.cal_edit) {
        bool editing = ui.model->calibration_run.state == CAL_IDLE;
        bool adjust  = editing && ui_cal_adjustable();
        rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, adjust ? LV_SYMBOL_MINUS : LV_SYMBOL_LEFT,
               LV_SYMBOL_CLOSE);
        rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54, adjust ? LV_SYMBOL_PLUS : "",
               editing ? LV_SYMBOL_OK : LV_SYMBOL_LEFT);
        return;
    }
    if (ui.volume_edit) {
        rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, LV_SYMBOL_MINUS, "");
        rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54, LV_SYMBOL_PLUS, "");
        return;
    }
    if (ui.confirm_otg) {
        rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, LV_SYMBOL_CLOSE, LV_SYMBOL_CLOSE);
        rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54, "", LV_SYMBOL_POWER);
        return;
    }
    if (ui.settings && ui.charging_menu) {
        const char *notice = NULL;
        Color color        = ui.theme.bad;
        if (ui.model->pending) {
            notice = ui.model->starting_otg ? TR("B: Cancel", "B 取消") : TR("Applying...", "写入中");
            color  = ui.theme.out;
        } else if (ui.blocked_until) {
            notice = TR("Check fault", "请检查故障");
            if (!ui.model->charger_online)
                notice = TR("AW offline", "充电芯片离线");
            else if (ui.model->charger.otg)
                notice = TR("Turn off OTG", "请先关闭 OTG");
            else if (ui.model->charger.enabled && (ui.row == 3 || ui.row == 5))
                notice = TR("Stop charging", "请先关闭充电");
            else if (ui.model->usb)
                notice = TR("Unplug HAT USB", "断开 HAT 电源");
        } else if (ui.model->result_at &&
                   ui.model->now - ui.model->result_at < (ui.model->result == POWER_OK ? 1300u : 3000u)) {
            const char *results[] = {
                [POWER_OK]          = TR("Applied", "已生效"),
                [POWER_OFFLINE]     = TR("AW offline", "充电芯片离线"),
                [POWER_INPUT]       = TR("Check input", "请检查输入"),
                [POWER_FAULT]       = TR("Check cell", "请检查电池"),
                [POWER_WRITE]       = TR("Verify failed", "回读失败"),
                [POWER_BUS]         = TR("I2C error", "I2C 通信失败"),
                [POWER_OTG_START]   = TR("OTG not ready", "升压未就绪"),
                [POWER_BOOST_FAULT] = ui_fault_name(0, ui.model->result_boost_fault),
            };
            notice = results[ui.model->result];
            if (ui.model->result == POWER_OK) color = ui.theme.in;
        }
        if (notice) {
            // Occupy the title on narrow screens. In landscape float over the
            // opposite end of the list, clear of the selected row and both keys.
            int cy = ui.portrait ? 12 : ui.row < 2 ? 96 : 15;
            int w  = ui.portrait ? ui.width - 6 : ui.width - 12;
            int x  = (ui.width - w) / 2;
            ui_box(x - 2, cy - 13, w + 4, 27, 0, ui.theme.bg);
            ui_box(x, cy - 10, w, 21, 7, ui_mix(ui.theme.bg, color, 0.17f));
            ui_text(ui.width / 2, cy, CENTER, 12, color, "%s", notice);
        }
    }
    if (ui.settings) {
        ui_text(ui.portrait ? 16 : 29, y, CENTER, 12, ui.theme.muted, "%s",
                ui.charging_menu && !ui.model->hardware ? TR("SIM", "模拟") : LV_SYMBOL_SETTINGS);
    } else {
        int spacing = ui.portrait ? 5 : 8;
        for (int i = 0; i < PAGES; i++) {
            float dist  = fabsf(fmodf(ui.position, PAGES) - i);
            float focus = fmaxf(0, 1 - fminf(dist, PAGES - dist));
            int w       = 3 + lroundf((spacing - 4) * focus);
            ui_box(6 + i * spacing - w / 2, y - 1, w, 3, 2, ui_mix(ui.theme.rail, ui.accent, focus));
        }
        if (!ui.portrait && !ui.model->hardware) ui_text(61, y, CENTER, 12, ui.theme.muted, TR("SIM", "模拟"));
    }
    rocker(1, ui.portrait ? 59 : 120, ui.portrait ? 52 : 82, ui.settings ? LV_SYMBOL_DOWN : LV_SYMBOL_RIGHT,
           ui.settings ? LV_SYMBOL_CLOSE : LV_SYMBOL_HOME);
    rocker(2, ui.portrait ? 111 : 210, ui.portrait ? 42 : 54, ui.settings ? LV_SYMBOL_OK : actions[selected],
           ui.settings ? LV_SYMBOL_CLOSE : hold_b);
}
