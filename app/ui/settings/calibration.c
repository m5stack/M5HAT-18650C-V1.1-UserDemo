#include "ui/state.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include <stdio.h>

const char *ui_cal_name(int item)
{
    static const char *names[][2] = {{"Zero current", "电流调零"}, {"Voltage", "电压校准"},    {"Current", "电流校准"},
                                     {"Cell R", "电芯内阻"},       {"Reset cal.", "重置校准"}, {"Back", "返回"}};
    return names[item][ui.model->prefs.chinese];
}

bool ui_cal_adjustable(void)
{
    return ui.row >= CAL_VOLTAGE && ui.row <= CAL_RESISTANCE;
}

void ui_calibration_panel(void)
{
    int x               = ui.width / 2;
    CalibrationRun *run = &ui.model->calibration_run;
    ui_text(x, ui.portrait ? 20 : 10, CENTER, 14, ui.theme.text, "%s", ui_cal_name(ui.row));
    if (run->state != CAL_IDLE) {
        const char *messages[] = {"",
                                  TR("Sampling", "采样中"),
                                  TR("Saving", "保存中"),
                                  TR("Saved", "已保存"),
                                  TR("Check load", "请检查负载"),
                                  TR("Out of range", "超出范围"),
                                  TR("Save failed", "保存失败")};
        ui_text(x, ui.portrait ? 94 : 45, CENTER, 14, run->state >= CAL_UNSTABLE ? ui.theme.warn : ui.theme.in, "%s",
                messages[run->state]);
        if (run->state == CAL_SAMPLING) {
            ui_box(18, ui.height / 2, ui.width - 36, 5, 2, ui.theme.rail);
            ui_box(18, ui.height / 2, (ui.width - 36) * run->count / 20, 5, 2, ui.theme.out);
        } else if (run->state == CAL_SAVED && run->item <= CAL_CURRENT) {
            float raw        = run->sum / run->count;
            float reference  = run->item == CAL_ZERO ? 0 : run->reference;
            bool voltage     = run->item == CAL_VOLTAGE;
            float corrected  = voltage ? ui.model->live.volts * 1000 : ui.model->live.ma;
            const char *unit = voltage ? "mV" : "mA";
            ui_text(x, ui.portrait ? 125 : 66, CENTER, 12, ui.theme.muted, TR("Raw %+.2f %s", "原差 %+.2f %s"),
                    raw - reference, unit);
            if (ui.model->live.valid)
                ui_text(x, ui.portrait ? 149 : 84, CENTER, 12, ui.theme.text, TR("Now %+.2f %s", "现差 %+.2f %s"),
                        corrected - reference, unit);
            ui_text(x, ui.portrait ? 190 : 102, CENTER, 12, ui.theme.muted, TR("A  Back", "A 返回"));
        } else
            ui_text(x, ui.portrait ? 151 : 84, CENTER, 12, ui.theme.muted, TR("A  Back", "A 返回"));
        return;
    }
    const char *hint = TR("Meter reading", "输入仪表读数");
    char line[32];
    if (ui.row == CAL_RESET) {
        hint = TR("Meter + cell R", "仪表及本芯内阻");
        snprintf(line, sizeof(line), "%s", TR("Defaults", "恢复默认"));
    } else if (ui.row == CAL_ZERO) {
        hint = TR("Confirm 0 mA", "确认外部零电流");
        snprintf(line, sizeof(line), "%+.2f mA", ui.model->raw.ma);
    } else {
        const char *unit = ui.row == CAL_VOLTAGE ? "mV" : ui.row == CAL_CURRENT ? "mA" : "mOhm";
        if (ui.row == CAL_CURRENT) hint = TR("Load >=100 mA", "放电至少100mA");
        if (ui.row == CAL_RESISTANCE) hint = TR("Measured R", "输入实测内阻");
        snprintf(line, sizeof(line), "%d %s", ui.reference, unit);
        ui_text(x, ui.portrait ? 138 : 71, CENTER, 12, ui.theme.muted, TR("A+B  Step %d", "A+B  步进 %d"), ui.step);
    }
    bool blocked = !reset_allowed(ui.model, SYS_CAL) ||
                   (ui.row <= CAL_CURRENT && (!ui.model->raw.valid || !ui.model->charger_online));
    if (blocked) {
        hint = (!ui.model->raw.valid || !ui.model->charger_online) ? TR("Check HAT", "检查电池帽")
                                                                   : TR("CHG / OTG off!", "请关充电和OTG");
        if (ui.model->lab.manual) hint = TR("Stop test", "先停止测试");
        snprintf(line, sizeof(line), "--");
    }
    ui_text(x, ui.portrait ? 58 : 29, CENTER, 12, blocked ? ui.theme.warn : ui.theme.muted, "%s", hint);
    ui_text(x, ui.portrait ? 96 : 50, CENTER, 20, ui.theme.out, "%s", line);
    if (ui.portrait) {
        ui_text(x, 187, CENTER, 12, ui.theme.muted, TR("Hold A / B", "长按 A / B"));
        ui_text(x, 206, CENTER, 12, ui.theme.text, TR("Back / Save", "返回 / 保存"));
    } else {
        ui_text(x, 96, CENTER, 12, ui.theme.muted, TR("Hold A: Back    B: Save", "长按 A 返回    长按 B 保存"));
    }
}
