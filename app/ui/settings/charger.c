#include "ui/state.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include <math.h>
#include <stdio.h>

void ui_track_charger(uint32_t elapsed)
{
    const Charger *cfg = &ui.model->charger;
    unsigned values[]  = {charge_ma(cfg), cfg->voltage_mv, (unsigned)ui.model->capacity};
    bool active        = ui.settings && ui.charging_menu && ui.model->charger_online;
    for (int i = 0; i < 3; ++i) {
        if (!ui.limits_ready || !active) {
            ui.previous_limits[i] = values[i];
        } else if (ui.limits[i] != values[i]) {
            ui.previous_limits[i] = ui.limits[i];
            ui.limit_at[i]        = ui.model->now;
        }
        ui.limits[i] = values[i];
    }
    const bool on[] = {cfg->enabled, cfg->otg};
    for (int i = 0; i < 2; ++i) {
        float target = on[i] ? 1 : 0;
        if (!ui.limits_ready || !active)
            ui.switches[i] = target;
        else
            ui.switches[i] += (target - ui.switches[i]) * (1 - expf(-(float)elapsed / 50));
    }
    ui.limits_ready = active;
}

static void limit_value(int index, int x, int y, Color ink, Color bg)
{
    unsigned current = ui.limits[index], before = ui.previous_limits[index];
    float t       = ui_ease((ui.model->now - ui.limit_at[index]) / 180.f);
    int direction = current > before ? 1 : -1;
    if (current == before) t = 1;
    bool outgoing = t < 0.4f;
    unsigned v    = outgoing ? before : current;
    float travel  = outgoing ? -t / 0.4f : (1 - t) / 0.6f;
    char label[20];
    if (!v)
        snprintf(label, sizeof(label), "--");
    else if (index == 1)
        snprintf(label, sizeof(label), "%u.%02u V", v / 1000, (v % 1000) / 10);
    else
        snprintf(label, sizeof(label), "%u %s", v, index == 0 ? "mA" : "mAh");
    ui_text(x, y + lroundf(direction * 5 * travel), RIGHT, 14, ui_mix(ink, bg, 0.58f * fabsf(travel)), "%s", label);
}

static void power_switch(int index, int x, int y, Color ink)
{
    float position    = ui.switches[index];
    bool on           = index ? ui.model->charger.otg : ui.model->charger.enabled;
    const char *label = on ? TR("On", "开启") : TR("Off", "关闭");
    if (index && !on && ui.model->usb) label = TR("USB in", "输入中");
    ui_text(x - 32, y, RIGHT, 12, on ? ui.theme.in : ink, "%s", label);
    ui_box(x - 26, y - 6, 26, 13, 7, ui_mix(ui.theme.rail, ui.theme.in, position));
    ui_box(x - 24 + lroundf(position * 13), y - 4, 9, 9, 5, ui_mix(ui.theme.text, ui.theme.bg, position));
}

void ui_charger_panel(void)
{
    const Preferences *p      = &ui.model->prefs;
    const char *power_names[] = {
        TR("Current", "充电电流"),  TR("Voltage", "充电电压"), TR("Charging", "充电使能"), "USB OTG",
        TR("Capacity", "电池容量"), TR("Preset", "预设"),      TR("Back", "返回")};
    const char *power_icons[] = {LV_SYMBOL_CHARGE,    LV_SYMBOL_BATTERY_FULL, LV_SYMBOL_POWER, LV_SYMBOL_UPLOAD,
                                 LV_SYMBOL_BATTERY_3, LV_SYMBOL_LIST,         LV_SYMBOL_LEFT};
    const char *presets[]     = {TR("Longevity", "长寿命"), TR("Daily", "日常使用"), TR("Full", "完整充电"),
                                 TR("Custom", "自定义")};
    enum { VISIBLE = 4 };
    const int count = sizeof(power_names) / sizeof(power_names[0]);
    int top         = ui.portrait ? 27 : 2;
    int pitch       = ui.portrait ? 47 : 27;
    int bottom      = top + VISIBLE * pitch;
    float wrap      = ui_wrap_progress();
    float scroll    = fminf(count - VISIBLE, fmaxf(0, ui.row_y - 2));
    float focus     = ui.row_y - scroll;
    if (ui.wrapping) scroll = count - VISIBLE + VISIBLE * wrap;
    int first_y   = top - lroundf(scroll * pitch);
    int highlight = ui.wrapping ? first_y + count * pitch : top + lroundf(focus * pitch);
    Color panel   = ui_mix(ui.theme.surface, ui.theme.out, 0.20f);
    if (ui.wrapping && wrap < 0.25f)
        ui_box(4, highlight - pitch, ui.width - 12, pitch - 2, 7, ui_mix(panel, ui.theme.bg, 4 * wrap));
    ui_box(4, highlight, ui.width - 12, pitch - 2, 7, panel);
    ui_box(5, highlight + 6, 3, pitch - 14, 2, ui.theme.out);
    for (int slot = (int)scroll; slot <= (int)scroll + VISIBLE; ++slot) {
        int y = first_y + slot * pitch;
        if (y + pitch <= top || y >= bottom) continue;
        int i         = slot % count;
        bool selected = i == ui.row;
        int center    = y + pitch / 2 - 1;
        bool stacked  = ui.portrait && i < count - 1;
        int value_y   = center + (stacked ? 9 : 0);
        Color ink     = selected ? ui.theme.out : ui.theme.text;
        ui_text(20, center, CENTER, 14, selected ? ui.theme.out : ui.theme.muted, "%s", power_icons[i]);
        ui_text(34, center - (stacked ? 10 : 0), LEFT, 12, stacked && !selected ? ui.theme.muted : ui.theme.text, "%s",
                power_names[i]);
        if (i < 4 && !ui.model->charger_online)
            ui_text(ui.width - 15, value_y, RIGHT, 14, ui.theme.muted, "--");
        else if (i == 2 || i == 3)
            power_switch(i - 2, ui.width - 15, value_y, ink);
        else if (i == 5)
            ui_text(ui.width - 15, value_y, RIGHT, 14, ink, "%s", presets[p->options.preset]);
        else if (i < 5)
            limit_value(i == 4 ? 2 : i, ui.width - 15, value_y, ink, selected ? panel : ui.theme.bg);
    }
    // Mask partial rows during scrolling before drawing the header and key hints.
    ui_box(0, 0, ui.width, top, 0, ui.theme.bg);
    ui_box(0, bottom, ui.width, ui.height - bottom, 0, ui.theme.bg);
    if (ui.portrait) {
        ui_text(10, 12, LEFT, 14, ui.theme.text, TR("Charger", "充电管理"));
        ui_text(ui.width - 10, 12, RIGHT, 12, ui.theme.muted, "%d/%d", ui.row + 1, count);
    }
    int rail  = bottom - top - 6;
    int thumb = rail * VISIBLE / count;
    ui_box(ui.width - 4, top + 2, 2, rail, 1, ui.theme.rail);
    float fraction = ui.wrapping ? 1 - wrap : scroll / (count - VISIBLE);
    ui_box(ui.width - 4, top + 2 + lroundf(fraction * (rail - thumb)), 2, thumb, 1, ui.theme.out);
}
