#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>
#include <stdio.h>

const char *ui_fault_name(unsigned charge, unsigned boost)
{
    static const char *charge_faults[][2] = {{"Normal", "正常"},           {"Input high", "输入过压"},
                                             {"Input sleep", "输入休眠"},  {"Weak/no input", "无输入或欠压"},
                                             {"Output high", "输出过压"},  {"Overheated", "过热关断"},
                                             {"CHG fault 6", "充电故障6"}, {"No cell", "未装电池"}};
    static const char *boost_faults[][2]  = {{"Normal", "正常"},           {"OTG high V", "升压过压"},
                                             {"OTG overload", "升压过载"}, {"OTG low cell", "升压电池欠压"},
                                             {"OTG fault 4", "升压故障4"}, {"OTG too hot", "升压过热"},
                                             {"OTG fault 6", "升压故障6"}, {"OTG fault 7", "升压故障7"}};
    return boost ? boost_faults[boost][ui.model->prefs.chinese] : charge_faults[charge][ui.model->prefs.chinese];
}

const char *ui_charger_status(void)
{
    if (ui.model->safety_error) return TR("Limit mismatch", "限值不符");
    if (!ui.model->charger_online) return TR("AW offline", "充电芯片离线");
    if (ui.model->status == NO_CELL || ui.model->status == LOST || ui.model->status == HIGH_CELL ||
        ui.model->status == OVER_CURRENT)
        return ui_states[ui.model->status][ui.model->prefs.chinese];
    if (ui.model->boost_fault || ui.model->charge_fault)
        return ui_fault_name(ui.model->charge_fault, ui.model->boost_fault);
    if (ui.model->charger.otg) return TR("Set 5.05 V", "目标 5.05 V");
    if (ui.model->cd) return TR("CD disabled", "引脚禁充");
    if (ui.model->status == FAULT) return TR("Charger fault", "充电异常");
    if (!ui.model->charger.enabled) return TR("Stopped", "已停止充电");
    if (ui.model->dpm && ui.model->charge_state == 1) return TR("Input limited", "输入受限");
    if (ui.model->analysis.phase == PHASE_CC) return TR("CC (est.)", "恒流估算");
    if (ui.model->analysis.phase == PHASE_CV) return TR("CV (est.)", "恒压估算");
    if (ui.model->charge_state == 2) {
        if (ui.model->charger.voltage_mv < 4200) return TR("At limit", "已达上限");
        return ui.model->gauge.full ? TR("Full", "已充满") : TR("Charge done", "充电结束");
    }
    return TR("Ready", "待机");
}

static void power_path(void)
{
    ui_header(TR("POWER PATH", "供电详情"));
    ui_detail(0, "HAT USB-C", ui_charger_status());
    const char *host = ui.model->host.full       ? TR("Full (est.)", "估计已满")
                       : ui.model->host_charging ? TR("Charging", "充电中")
                                                 : TR("Idle", "未充电");
    ui_detail(1, "StickS3", ui.model->host_volts ? host : "--");
    char capacity[24], runtime[32] = "--";
    snprintf(capacity, sizeof(capacity), "%.0f mAh", ui.model->capacity);
    ui_detail(2, TR("Cell capacity", "电池容量"), capacity);
    bool charging = ui.model->analysis.phase == PHASE_CC || ui.model->analysis.phase == PHASE_CV;
    int minutes   = ui.model->analysis.eta_minutes;
    if (minutes)
        snprintf(runtime, sizeof(runtime), TR("%dh %02dm", "%d时%02d分"), minutes / 60, minutes % 60);
    else if (charging && !ui.model->dpm && ui.model->analysis.phase == PHASE_CV && ui.model->live.ma < 0)
        snprintf(runtime, sizeof(runtime), "%s", TR("Tapering", "恒压收尾"));
    const char *eta =
        ui.model->charger.voltage_mv == 4200 ? TR("Time to full", "预计充满") : TR("Time to limit", "预计达上限");
    ui_detail(3, charging ? eta : TR("Est. runtime", "预计续航"), runtime);
}

static void charge_summary(void)
{
    bool active           = ui.model->analysis.active.target_mv != 0;
    const ChargeReport *r = active ? &ui.model->analysis.active : &ui.model->record.report;
    ui_header(active ? TR("CHARGE", "本次充电") : TR("LAST CHARGE", "上次充电"));
    if (!r->target_mv) {
        ui_text(ui.width / 2, ui.height / 2, CENTER, 14, ui.theme.muted, TR("No cycle yet", "暂无充电记录"));
        return;
    }
    char value[32];
    snprintf(value, sizeof(value), "%.2f V", r->target_mv / 1000.f);
    ui_detail(0, active ? ui_charger_status() : TR("Done / target", "完成时目标"), value);
    for (int i = 0; i < 2; i++) {
        unsigned seconds = (i ? r->cv_ms : r->elapsed_ms) / 1000;
        snprintf(value, sizeof(value), "%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
        ui_detail(i + 1, i ? TR("CV (est.)", "恒压估时") : TR("Elapsed", "充电时长"), value);
    }
    snprintf(value, sizeof(value), "%.2f mAh", r->mah);
    ui_detail(3, TR("Cell input", "电芯充入"), value);
}

static void charge_drop(void)
{
    const ChargeReport *r = &ui.model->record.report;
    ui_header(TR("LAST DONE", "上次充电结束"));
    if (!r->target_mv) {
        ui_text(ui.width / 2, ui.height / 2, CENTER, 14, ui.theme.muted, TR("No cycle yet", "暂无充电记录"));
        return;
    }
    char value[32];
    for (int i = 0; i < 2; i++) {
        Sample s = i ? r->after : r->before;
        snprintf(value, sizeof(value), "%.3f / %+.1f", s.volts, s.ma);
        ui_detail(i, i ? TR("+1s V / mA", "后1秒 V / mA") : TR("Before V / mA", "结束前 V / mA"),
                  s.valid ? value : "--");
    }
    snprintf(value, sizeof(value), "%+.1f mV", (r->before.volts - r->after.volts) * 1000);
    ui_detail(2, TR("Voltage drop", "电压回落"), r->after.valid ? value : "--");
    snprintf(value, sizeof(value), "%.3f V", r->rested_v);
    ui_detail(3, TR("Rest 30 min", "静置30分钟"), r->rested_v ? value : "--");
}

static void diagnostics(void)
{
    ui_header(TR("AW32257", "充电诊断"));
    char limits[32], reg[24];
    bool online = ui.model->charger_online;
    snprintf(reg, sizeof(reg), "0x%02X", ui.model->safety);
    ui_detail(0, "REG06", online || ui.model->safety_error ? reg : "--");
    Charger cap = {.current_code = charge_max_code(ui.model->safety)};
    snprintf(limits, sizeof(limits), "%u mA / 4.20 V", charge_ma(&cap));
    ui_detail(1, TR("Max", "有效上限"), online ? limits : "--");
    const char *check = ui.model->safety == CHARGE_SAFETY_REG ? TR("Verified", "回读一致") : TR("SW limit", "软件限值");
    if (!online) check = ui.model->safety_error ? TR("Mismatch", "回读不符") : TR("Offline", "离线");
    ui_detail(2, TR("Limit check", "限值检查"), check);
    ui_detail(3, TR("Last fault", "最近故障"),
              ui.model->last_fault ? ui_fault_name(ui.model->last_fault & 7, ui.model->last_fault >> 3) : "--");
}

static void calibration_status(void)
{
    ui_header(TR("CAL STATUS", "校准状态"));
    const Calibration *c = &ui.model->calibration;
    char values[4][24];
    snprintf(values[0], 24, "%+.2f mA", c->zero_ma);
    snprintf(values[1], 24, "%+.3f%%", 100 * (c->voltage_gain - 1));
    snprintf(values[2], 24, "%+.3f%%", 100 * (c->current_gain - 1));
    snprintf(values[3], 24, "%.0f mOhm", c->resistance_mohm);
    const char *labels[] = {TR("Zero offset", "电流零偏"), TR("Voltage trim", "电压修正"),
                            TR("Current trim", "电流修正"), TR("Cell R", "电芯内阻")};
    for (int i = 0; i < 4; i++) ui_detail(i, labels[i], c->measured & (1u << i) ? values[i] : TR("Unset", "未校准"));
}

static void flow_link(int start, int end, int direction, bool inferred)
{
    int fixed   = ui.portrait ? 67 : 60;
    Color color = inferred || direction > 0 ? ui.theme.out : ui.theme.in;
    int step    = inferred ? 5 : end - start;
    for (int i = start; i < end; i += step) {
        int length = inferred ? 2 : step;
        ui_box(ui.portrait ? fixed : i, ui.portrait ? i : fixed, ui.portrait ? 1 : length, ui.portrait ? length : 1, 0,
               ui.theme.muted);
    }
    if (!direction) return;
    for (int i = 0; i < 3; ++i) {
        float f    = fmodf(ui.flow - i * 0.08f + 1, 1);
        int pos    = start + lroundf((end - start) * (direction < 0 ? f : 1 - f));
        int radius = i ? 1 : 2;
        ui_box((ui.portrait ? fixed : pos) - radius, (ui.portrait ? pos : fixed) - radius, 2 * radius + 1,
               2 * radius + 1, radius, ui_mix(ui.theme.rail, color, 1 - i * 0.29f));
    }
}

static void power_flow(void)
{
    ui_header(TR("POWER FLOW", "能量流向"));
    bool valid    = ui.model->live.valid && ui.model->charger_online && ui.model->status < OVER_CURRENT;
    bool otg      = valid && ui.model->charger.otg;
    bool input    = valid && ui.model->input_present && !otg;
    int direction = !valid ? 0 : ui.model->live.ma < -5 ? -1 : ui.model->live.ma > 5 ? 1 : 0;
    int x = ui.portrait ? 67 : 31, y = ui.portrait ? 58 : 60;
    Color wire      = otg ? ui.theme.out : input ? ui.theme.in : ui.theme.muted;
    float connected = ui_ease((ui.model->now - ui.model->input_since) / 700.f);
    if (input) wire = ui_mix(ui.theme.muted, wire, connected);
    if (input) y += lroundf(5 * (1 - connected));
    ui_box(x - 26, y - 15, 52, 30, 8, ui.theme.surface);
    ui_text(x, y - 6, CENTER, 12, wire, LV_SYMBOL_USB);
    ui_text(x, y + 7, CENTER, 12, wire, otg ? "OTG" : input ? "USB IN" : "USB-C");
    flow_link(ui.portrait ? 75 : 60, ui.portrait ? 91 : 83, otg ? 1 : input && direction < 0 ? -1 : 0, false);
    x = ui.portrait ? 67 : 119;
    y = ui.portrait ? 112 : 60;
    ui_box(x - 34, y - 20, 68, 40, 8, ui_mix(ui.theme.surface, ui.accent, 0.14f));
    ui_text(x, y - 10, CENTER, 12, ui.accent, "18650C");
    if (valid)
        ui_text(x, y + 7, CENTER, 20, ui.theme.text, "%.0f%%", ui.model->soc);
    else
        ui_text(x, y + 7, CENTER, 16, ui.theme.muted, "--");
    flow_link(ui.portrait ? 134 : 155, ui.portrait ? 152 : 172, direction > 0 && !otg && ui.model->host_volts ? -1 : 0,
              true);
    x = ui.portrait ? 67 : 205;
    y = ui.portrait ? 171 : 60;
    ui_box(x - 30, y - 17, 60, 34, 8, ui.theme.surface);
    ui_text(x, y - 8, CENTER, 12, ui.theme.muted, "StickS3");
    if (ui.model->host_volts)
        ui_text(x, y + 7, CENTER, 14, ui.theme.text, "%.0f%%", ui.model->host_soc);
    else
        ui_text(x, y + 7, CENTER, 14, ui.theme.muted, "--");
    if (valid) ui_text(ui.width / 2, ui.portrait ? 204 : 99, CENTER, 14, ui.accent, "%+.1f mA", ui.model->live.ma);
}

void ui_cells(void)
{
    switch (ui.option[CELLS]) {
        case 1:
            power_path();
            return;
        case 2:
            charge_summary();
            return;
        case 3:
            charge_drop();
            return;
        case 4:
            diagnostics();
            return;
        case 5:
            calibration_status();
            return;
        case 6:
            power_flow();
            return;
    }
    ui_header(TR("BATTERIES", "双电池"));
    for (int i = 0; i < 2; i++) {
        int y     = ui.portrait ? 57 + i * 86 : 37 + i * 44;
        int bar_y = y + (ui.portrait ? 47 : 14), span = ui.width - 25;
        float amount = i ? ui.model->host_soc / 100 : ui.level;
        Color color  = ui_cell_ink(i ? ui.model->host_soc : ui.model->soc, i ? ui.theme.in : ui.accent);
        ui_text(10, y, LEFT, 16, ui.theme.text, i ? "StickS3" : "18650C");
        ui_box(10, bar_y, span, 10, 3, ui.theme.rail);
        ui_box(ui.width - 13, bar_y + 2, 3, 6, 1, ui.theme.muted);
        if (i ? !ui.model->host_volts : !ui.model->live.valid) {
            ui_text(ui.width - 10, y, RIGHT, 16, ui.theme.muted, "--");
            continue;
        }
        if (i && (ui.model->host.full || ui.model->host_charging))
            ui_text(ui.portrait ? 113 : 84, y, CENTER, 12, color, "%s",
                    ui.model->host.full ? LV_SYMBOL_OK : LV_SYMBOL_CHARGE);
        ui_text(ui.portrait ? 10 : 154, y + (ui.portrait ? 24 : 0), ui.portrait ? LEFT : RIGHT, 14, ui.theme.muted,
                "%.2f V", i ? ui.model->host_volts : ui.model->live.volts);
        ui_text(ui.width - 9, y + (ui.portrait ? 24 : 0), RIGHT, ui.portrait ? 16 : 20, color, "%.0f%%", 100 * amount);
        ui_box(10, bar_y, lroundf(span * amount), 10, 3, color);
        if (i ? ui.model->host_charging : ui.model->status == CHARGE) {
            int x = lroundf((span * amount - 10) * (ui.model->now % 1550) / 1550.f);
            if (x > 0) ui_box(10 + x, bar_y + 2, 9, 6, 3, ui_mix(color, ui.theme.text, 0.7f));
        }
    }
}
