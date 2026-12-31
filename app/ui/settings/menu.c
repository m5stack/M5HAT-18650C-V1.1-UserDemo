#include "ui/state.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include <math.h>
#include <stdio.h>

static const char *volume_icon(uint8_t value)
{
    if (!value) return LV_SYMBOL_MUTE;
    return value < 65 ? LV_SYMBOL_VOLUME_MID : LV_SYMBOL_VOLUME_MAX;
}

static void volume_panel(void)
{
    int center = ui.width / 2, y = ui.height / 2 - 13;
    int span      = ui.width - 36;
    uint8_t value = ui.model->prefs.volume;
    ui_text(center, y - (ui.portrait ? 68 : 42), CENTER, 14, ui.theme.text, TR("Buzzer", "蜂鸣器"));
    ui_text(center - 36, y - 8, CENTER, 20, ui.theme.out, "%s", volume_icon(value));
    ui_text(center + 9, y - 8, CENTER, 32, ui.theme.text, "%u", value);
    int fill = lroundf(span * ui.volume_bar / 100);
    ui_box(18, y + 17, span, 6, 3, ui.theme.rail);
    ui_box(18, y + 17, fill, 6, 3, ui.theme.out);
    ui_box(13 + fill, y + 15, 10, 10, 5, ui.theme.text);
    ui_text(center, y + (ui.portrait ? 54 : 42), CENTER, 12, ui.theme.muted, TR("A + B  Back", "A + B  返回"));
}

float ui_wrap_progress(void)
{
    return ui.wrapping ? ui_ease((ui.model->now - ui.wrap_at) / 200.f) : 1;
}

// Carry the focus through the list boundary instead of retracing every row.
void ui_menu_focus(int top, int pitch, int count)
{
    int y        = top + lroundf(pitch * ui.row_y);
    Color active = ui_mix(ui.theme.surface, ui.theme.out, 0.20f);
    if (ui.wrapping) {
        float t = ui_wrap_progress();
        int end = top + (count - 1) * pitch;
        int h   = lroundf((pitch - 1) * (1 - t));
        ui_box(4, end + pitch - 1 - h, ui.width - 8, h, 6, ui_mix(ui.theme.bg, active, 1 - t));
        ui_box(4, top, ui.width - 8, pitch - 1 - h, 6, active);
        ui_box(5, top + 3, 3, pitch - 7 - h, 2, ui.theme.out);
        return;
    }
    ui_box(4, y, ui.width - 8, pitch - 1, 6, active);
    ui_box(5, y + 4, 3, pitch - 9, 2, ui.theme.out);
}

static void options_panel(void)
{
    const Options *o    = &ui.model->prefs.options;
    const char *times[] = {"30s", "1m", "3m", "5m", TR("Never", "常亮")};
    const char *names[] = {TR("Sleep", "息屏"),    TR("Key tones", "按键音"), TR("Events", "事件音"),
                           TR("Alarms", "告警音"), TR("System", "系统管理"),  TR("Back", "返回")};
    const char *plots[] = {TR("Window", "时间窗"), TR("Filter", "滤波"), TR("Pause", "暂停"), TR("Back", "返回")};
    int count = ui.plot_menu ? 4 : 6;
    int pitch = (ui.portrait ? 186 : 110) / count;
    int top   = ui.portrait ? 26 : 1;
    if (ui.portrait)
        ui_text(67, 12, CENTER, 14, ui.theme.text, "%s",
                ui.plot_menu ? TR("Waveform", "波形设置") : TR("More", "更多设置"));
    ui_menu_focus(top, pitch, count);
    for (int i = 0; i < count; i++) {
        int y         = top + i * pitch + pitch / 2;
        Color ink     = i == ui.row ? ui.theme.out : ui.theme.muted;
        const char *v = LV_SYMBOL_LEFT;
        if (ui.plot_menu) {
            if (i == 0) v = ui_windows[ui.window];
            if (i == 1) v = ui.smooth ? TR("Smooth", "平滑") : TR("Raw", "原始");
            if (i == 2) v = LV_SYMBOL_PAUSE;
        } else if (i == 0)
            v = times[o->timeout];
        else if (i <= 3)
            v = o->sounds & (1u << (i - 1)) ? TR("On", "开启") : TR("Off", "关闭");
        else if (i == 4)
            v = LV_SYMBOL_RIGHT;
        ui_text(13, y, LEFT, 12, ui.theme.text, "%s", ui.plot_menu ? plots[i] : names[i]);
        ui_text(ui.width - 12, y, RIGHT, 12, ink, "%s", v);
    }
}

void ui_settings(void)
{
    if (ui.system_menu) {
        ui_system_panel();
        return;
    }
    if (ui.plot_menu || ui.extra_menu) {
        options_panel();
        return;
    }
    if (ui.cal_edit) {
        ui_calibration_panel();
        return;
    }
    if (ui.volume_edit) {
        volume_panel();
        return;
    }
    if (ui.confirm_otg) {
        int y = ui.height / 2 - 12;
        ui_text(ui.width / 2, y - 30, CENTER, 16, ui.theme.warn, "OTG 5.05 V");
        ui_text(ui.width / 2, y - 3, CENTER, 12, ui.theme.text, TR("Unplug HAT USB-C", "请断开 HAT 输入"));
        ui_text(ui.width / 2, y + 24, CENTER, 12, ui.theme.out, TR("Hold B to enable", "长按 B 开启"));
        ui_text(ui.width / 2, y + 43, CENTER, 12, ui.theme.muted, TR("A  Cancel", "A 取消"));
        return;
    }
    if (ui.charging_menu) {
        ui_charger_panel();
        return;
    }
    const Preferences *p = &ui.model->prefs;
    const char *names[]  = {TR("Language", "语言"), TR("Charger", "充电管理"), TR("Rotate", "旋转"),
                            TR("Light", "背光"),    TR("Buzzer", "蜂鸣器"),    TR("Calibrate", "测量校准"),
                            TR("More", "更多设置")};
    const char *icons[]  = {LV_SYMBOL_KEYBOARD,     LV_SYMBOL_CHARGE,   LV_SYMBOL_REFRESH, LV_SYMBOL_EYE_OPEN,
                            volume_icon(p->volume), LV_SYMBOL_SETTINGS, LV_SYMBOL_LIST};
    const char *lights[] = {TR("Auto", "自动"), TR("Bright", "常亮"), TR("Eco", "节能")};
    char volume[5];
    snprintf(volume, sizeof(volume), "%u", p->volume);
    const char *values[] = {TR("EN", "ZH"),   LV_SYMBOL_RIGHT, p->rotate ? TR("Auto", "自动") : TR("Lock", "锁定"),
                            lights[p->light], volume,          LV_SYMBOL_RIGHT,
                            LV_SYMBOL_RIGHT};
    int count            = ui.cal_menu ? 6 : 7;
    int pitch            = ui.portrait ? 192 / count : 112 / count;
    int top              = ui.portrait ? 23 : 1;
    const char *title    = TR("Settings", "快捷设置");
    if (ui.cal_menu) title = TR("Calibrate", "测量校准");
    if (ui.portrait) ui_text(67, 11, CENTER, 12, ui.theme.text, "%s", title);
    ui_menu_focus(top, pitch, count);
    for (int i = 0; i < count; i++) {
        int y     = top + i * pitch + pitch / 2;
        Color ink = i == ui.row ? ui.theme.out : ui.theme.muted;
        if (ui.cal_menu) {
            const Calibration *c = &ui.model->calibration;
            char val[20]         = "";
            if (i == CAL_ZERO) snprintf(val, sizeof(val), "%+.2f mA", c->zero_ma);
            if (i == CAL_VOLTAGE) snprintf(val, sizeof(val), "x%.5f", c->voltage_gain);
            if (i == CAL_CURRENT) snprintf(val, sizeof(val), "x%.5f", c->current_gain);
            if (i == CAL_RESISTANCE) snprintf(val, sizeof(val), "%.0f mOhm", c->resistance_mohm);
            int dy = ui.portrait && i < CAL_RESET ? 8 : 0;
            ui_text(14, y - dy, LEFT, 12, ui.theme.text, "%s", ui_cal_name(i));
            if (i < CAL_RESET)
                ui_text(ui.width - 12, y + dy, RIGHT, 12, ink, "%s", val);
            else
                ui_text(ui.width - 12, y, RIGHT, 12, ink, "%s", i == CAL_RESET ? LV_SYMBOL_REFRESH : LV_SYMBOL_LEFT);
            continue;
        }
        ui_text(21, y, CENTER, 14, ink, "%s", icons[i]);
        ui_text(ui.portrait ? 33 : 36, y, LEFT, 12, ui.theme.text, "%s", names[i]);
        ui_text(ui.width - 12, y, RIGHT, ui.portrait ? 12 : 14, ink, "%s", values[i]);
    }
}
