#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

const char *const ui_states[][2] = {
    {"IDLE", "待机"},         {"DISCHARGE", "放电中"},     {"CHARGING", "充电中"},    {"FULL", "已充满"},
    {"AT LIMIT", "已达上限"}, {"OTG OUT", "OTG 输出"},     {"LOW CELL", "低电压"},    {"OVERCURRENT", "过流"},
    {"HIGH CELL", "过压"},    {"I2C OFFLINE", "通信中断"}, {"CHG FAULT", "充电异常"}, {"NO CELL", "未装电池"}};
const char *const ui_units[]      = {"mA", "V", "W"};
const char *const ui_metrics[][2] = {{"CURRENT", "电流"}, {"VOLTAGE", "电压"}, {"POWER", "功率"}};
const char *const ui_windows[]    = {"10s", "60s", "5m", "30m", "2h"};

LV_FONT_DECLARE(han);
float ui_ease(float t)
{
    if (t >= 1) return 1;
    if (t <= 0) return 0;
    return t * t * (3 - 2 * t);
}

Color ui_mix(Color a, Color b, float ratio)
{
    Color result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        float x = (a >> shift) & 255, y = (b >> shift) & 255;
        result |= (Color)lroundf(x + (y - x) * ratio) << shift;
    }
    return result;
}

void ui_box(int x, int y, int w, int h, int radius, Color color)
{
    if (w <= 0 || h <= 0) return;
    x += ui.offset;
    y += ui.lift;
    lv_area_t area = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius   = radius;
    d.bg_color = lv_color_hex(ui.visibility < 1 ? ui_mix(ui.theme.bg, color, ui.visibility) : color);
    d.bg_opa   = LV_OPA_COVER;
    lv_draw_rect(ui.layer, &d, &area);
}

void ui_line(int x, int y, int x2, int y2, int thickness, Color color)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1          = (lv_point_precise_t){x + ui.offset, y + ui.lift};
    d.p2          = (lv_point_precise_t){x2 + ui.offset, y2 + ui.lift};
    d.width       = thickness;
    d.round_start = d.round_end = 1;
    d.color                     = lv_color_hex(ui.visibility < 1 ? ui_mix(ui.theme.bg, color, ui.visibility) : color);
    lv_draw_line(ui.layer, &d);
}

const lv_font_t *ui_font(int size)
{
    switch (size) {
        case 32:
            return &lv_font_montserrat_32;
        case 28:
            return &lv_font_montserrat_28;
        case 24:
            return &lv_font_montserrat_24;
        case 20:
            return &lv_font_montserrat_20;
        case 16:
            return &lv_font_montserrat_16;
        case 14:
            return &lv_font_montserrat_14;
        default:
            return &lv_font_montserrat_12;
    }
}

void ui_text(int x, int y, int align, int size, Color color, const char *format, ...)
{
    char str[64];
    va_list args;
    va_start(args, format);
    vsnprintf(str, sizeof(str), format, args);
    va_end(args);
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text       = str;
    d.text_local = 1;
    d.font       = ui_font(size);
    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        if (*p >= 0xe4 && *p <= 0xe9) {
            d.font = &han;
            break;
        }
    }
    d.color = lv_color_hex(ui.visibility < 1 ? ui_mix(ui.theme.bg, color, ui.visibility) : color);
    lv_point_t bounds;
    lv_text_get_size(&bounds, str, d.font, 0, 0, 600, LV_TEXT_FLAG_NONE);
    x += ui.offset - bounds.x * align / 2;
    y += ui.lift - bounds.y / 2;
    lv_area_t area = {x, y, x + bounds.x + 1, y + bounds.y};
    lv_draw_label(ui.layer, &d, &area);
}

float ui_value(Sample s, int metric)
{
    if (metric == 0) return s.ma;
    if (metric == 1) return s.volts;
    return s.watts;
}

void ui_reading(int metric, int x, int y, int size, Color color)
{
    const float v = ui.shown[metric];
    if (!ui.model->live.valid)
        ui_text(x, y, RIGHT, size, ui.theme.muted, "--");
    else if (metric == 1)
        ui_text(x, y, RIGHT, size, color, "%.3f", v);
    else if (metric == 0)
        ui_text(x, y, RIGHT, size, color, fabsf(v) >= 1000 ? "%+.0f" : "%+.1f", v);
    else
        ui_text(x, y, RIGHT, size, color, "%+.2f", v);
    ui_text(x + 5, y + size / 7, LEFT, 12, ui.theme.muted, "%s", ui_units[metric]);
}

Color ui_cell_ink(float soc, Color normal)
{
    if (soc <= 10) return ui.theme.bad;
    if (soc <= 20) return ui.theme.warn;
    return normal;
}

void ui_header(const char *name)
{
    Color status      = ui_mix(ui.accent, ui.theme.text, ui.flash * 0.45f);
    const char *label = ui_states[ui.model->status][ui.model->prefs.chinese];
    if (ui.model->status == IDLE && ui.model->charger_online) {
        if (!ui.model->charger.enabled)
            label = TR("CHG OFF", "充电已关");
        else if (ui.model->charge_fault == 2 || ui.model->charge_fault == 3)
            label = TR("CHECK INPUT", "检查输入");
        else if (ui.model->charge_state == 1)
            label = TR("CHARGING", "充电中");
        else if (ui.model->charge_state == 2)
            label = TR("CHG DONE", "充电结束");
    }
    if (ui.model->status == CHARGE && ui.model->analysis.phase == PHASE_CV) label = TR("CV (est.)", "恒压估算");
    if (ui.model->status == CHARGE && ui.model->analysis.phase == PHASE_CC)
        label = ui.model->dpm ? TR("DPM", "输入受限") : TR("CC (est.)", "恒流估算");
    if (ui.model->status == FAULT) label = ui_charger_status();
    if (ui.paused) label = TR("A+B RESUME", "A+B 继续");
    if (ui.portrait) {
        ui_text(6, 12, LEFT, 12, ui.theme.muted, "%s", name);
        if (!ui.model->hardware) ui_text(129, 12, RIGHT, 12, ui.theme.muted, "SIM");

        ui_text(67, 31, CENTER, 14, status, "%s", label);
    } else {
        ui_box(8, 5, 4, 12, 2, ui.accent);
        ui_text(18, 11, LEFT, 12, ui.theme.text, "%s", name);
        ui_text(232, 11, RIGHT, 12, status, "%s", label);
        ui_box(8, 21, 224, 1, 0, ui.theme.rail);
    }
}

void ui_detail(int row, const char *name, const char *content)
{
    int y = ui.portrait ? 54 + row * 42 : 35 + row * 21;
    ui_text(10, y, LEFT, ui.portrait ? 12 : 14, ui.theme.muted, "%s", name);
    ui_text(ui.width - 10, y + (ui.portrait ? 18 : 0), RIGHT, 14, ui.theme.text, "%s", content);
}
