#include "ui/state.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include <stdio.h>

static const char *system_name(int item)
{
    const char *names[] = {TR("About", "关于设备"),        TR("Self-test", "硬件自检"),  TR("Storage", "存储状态"),
                           TR("Clear logs", "清除历史"),   TR("Reset cell", "重置电芯"), TR("Reset cal.", "重置校准"),
                           TR("Factory reset", "恢复出厂")};
    return names[item];
}

void ui_system_panel(void)
{
    int x = ui.width / 2;
    if (!ui.system_detail) {
        int pitch = ui.portrait ? 27 : 16;
        int top   = ui.portrait ? 24 : 1;
        if (ui.portrait) ui_text(x, 11, CENTER, 12, ui.theme.text, "%s", TR("System", "系统管理"));
        ui_menu_focus(top, pitch, SYS_COUNT);
        for (int i = 0; i < SYS_COUNT; i++) {
            int y     = top + pitch * i + pitch / 2;
            Color ink = i == ui.row ? ui.theme.out : ui.theme.muted;
            if (i >= SYS_HISTORY) ink = i == SYS_FACTORY ? ui.theme.bad : ui.theme.warn;
            ui_text(11, y, LEFT, 12, i == ui.row ? ui.theme.text : ui.theme.muted, "%s", system_name(i));
            ui_text(ui.width - 11, y, RIGHT, 12, ink, "%s", i >= SYS_HISTORY ? LV_SYMBOL_TRASH : LV_SYMBOL_RIGHT);
        }
        return;
    }
    bool erase = ui.row >= SYS_HISTORY;
    ui_text(x, ui.portrait ? 19 : 10, CENTER, 14, erase ? ui.theme.warn : ui.theme.out, "%s", system_name(ui.row));
    char value[24];
    if (ui.row == SYS_ABOUT) {
        ui_detail(0, "CellScope", ui.model->version);
        ui_detail(1, TR("Host", "主机"), "StickS3 K150");
        ui_detail(2, "HAT", "18650C V1.1");
        ui_detail(3, "ESP-IDF", ui.model->idf_version ? ui.model->idf_version : "--");
    } else if (ui.row == SYS_CHECK) {
        const char *devices[] = {"INA226", "AW32257", "BMI270", "ES8311"};
        bool ok[] = {ui.model->ina_ok, ui.model->charger_online && !ui.model->safety_error, ui.model->imu_ok,
                     ui.model->audio_ok};
        for (int i = 0; i < 4; i++) {
            int y = (ui.portrait ? 65 : 35) + i * (ui.portrait ? 40 : 21);
            ui_text(10, y, LEFT, 12, ui.theme.text, "%s", devices[i]);
            Color ink = !ui.model->hardware ? ui.theme.muted : ok[i] ? ui.theme.in : ui.theme.warn;
            ui_text(ui.width - 10, y, RIGHT, 12, ink, "%s", !ui.model->hardware ? "SIM" : ok[i] ? "OK" : "--");
        }
    } else if (ui.row == SYS_STORAGE) {
        snprintf(value, sizeof(value), "%u / %d", ui.model->archive.count, REPORT_COUNT);
        ui_detail(0, TR("Reports", "历史报告"), value);
        unsigned n = 0;
        for (int i = 0; i < ui.model->archive.count; i++)
            n += ui.model->archive.reports[i].cell == ui.model->archive.selected;
        snprintf(value, sizeof(value), "C%u  /  %u", ui.model->archive.selected + 1, n);
        ui_detail(1, TR("Cell / logs", "档案 / 记录"), value);
        ui_detail(2, TR("Archive", "历史存储"), ui.model->storage_error ? TR("Error", "异常") : "OK");
        ui_detail(3, TR("Settings", "设置存储"), ui.model->settings_error ? TR("Error", "异常") : "OK");
    } else {
        if (ui.row == SYS_CELL)
            snprintf(value, sizeof(value), "C%u  /  %.0f mAh", ui.model->archive.selected + 1, ui.model->capacity);
        else if (ui.row == SYS_HISTORY)
            snprintf(value, sizeof(value), TR("%u reports", "%u 条记录"), ui.model->archive.count);
        else
            snprintf(value, sizeof(value), "%s", ui.row == SYS_CAL ? "INA226 + R" : "CellScope");
        const char *scope[] = {TR("Logs from all cells", "全部档案记录"), TR("Cell + logs", "档案和记录"),
                               TR("Meter + cell R", "仪表及本芯内阻"), TR("Erase all data", "全部数据和设置")};
        bool allowed        = reset_allowed(ui.model, ui.row);
        const char *hint    = TR("Hold B to reset", "长按 B 确认");
        if (!allowed)
            hint = ui.model->lab.manual ? TR("Stop test", "先停止测试")
                   : ui.model->charger.enabled || ui.model->charger.otg || ui.model->pending
                       ? TR("CHG / OTG off", "关充电和输出")
                       : TR("Remove load", "请移除负载");
        if (ui.model->operation == OP_PENDING) hint = TR("Saving", "保存中");
        if (ui.model->operation == OP_OK) hint = TR("Done", "已完成");
        if (ui.model->operation == OP_ERROR) hint = TR("Save failed", "保存失败");
        ui_text(x, ui.portrait ? 76 : 36, CENTER, 14, ui.theme.text, "%s", value);
        ui_text(x, ui.portrait ? 107 : 57, CENTER, 12, ui.theme.muted, "%s", scope[ui.row - SYS_HISTORY]);
        ui_text(x, ui.portrait ? 165 : 81, CENTER, 12, ui.model->operation == OP_OK ? ui.theme.in : ui.theme.warn, "%s",
                hint);
        ui_text(x, ui.portrait ? 195 : 102, CENTER, 12, ui.theme.muted, "%s", TR("A   Back", "A   返回"));
    }
}
