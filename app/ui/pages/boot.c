#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include "assets/boot_marks.h"
#include <math.h>

static void draw_mask(const lv_image_dsc_t *mask, int x, int y, Color ink)
{
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.src         = mask;
    image.recolor     = lv_color_hex(ink);
    image.recolor_opa = LV_OPA_COVER;
    x += ui.offset;
    lv_area_t bounds = {x, y, x + mask->header.w - 1, y + mask->header.h - 1};
    lv_draw_image(ui.layer, &image, &bounds);
}

void ui_boot_title(float reveal)
{
    const float exit = ui_ease(reveal * 2);
    if (exit >= 1) return;
    const float logo_in  = ui_ease(ui.model->now / 260.f);
    const float model_in = ui_ease(((float)ui.model->now - 140) / 290);
    const float name_in  = ui_ease(((float)ui.model->now - 300) / 300);
    const int center     = ui.portrait ? 67 : 148;
    const int rise       = lroundf(6 * exit);
    const int logo_y     = (ui.portrait ? 14 : 10) + lroundf(5 * (1 - logo_in)) - rise;
    const int model_y    = (ui.portrait ? 182 : 78) + lroundf(6 * (1 - model_in)) - rise;
    const int name_y     = (ui.portrait ? 206 : 101) + lroundf(6 * (1 - name_in)) - rise;
    const Color blue     = ui.style == 2 ? 0x0086c9 : 0x009fea;
    const Color digits   = ui.style == 2 ? 0x00679f : 0x42caff;

    // Leave the logo and battery clear while the hardware probes settle.
    if (ui.model->now >= 500) {
        const char *status = TR("Checking HAT", "检测中");
        Color color        = ui.theme.muted;
        if (ui.model->now >= 850) {
            if (ui.model->safety_error)
                status = TR("Check limits", "检查安全值");
            else if (!ui.model->charger_online)
                status = TR("AW offline", "充电芯片离线");
            else if (!ui.model->live.valid && ui.model->status == NO_CELL)
                status = TR("No cell", "未装电池");
            else if (!ui.model->live.valid)
                status = TR("Check HAT", "检查电池帽");
            else if (ui.model->status >= LOW_CELL)
                status = ui_states[ui.model->status][ui.model->prefs.chinese];
            else if (ui.model->hardware && !ui.model->imu_ok)
                status = TR("IMU offline", "姿态传感器离线");
            else if (ui.model->hardware && !ui.model->audio_ok)
                status = TR("Audio offline", "音频离线");
            else
                status = NULL;
            color = status ? ui.theme.warn : ui.theme.in;
        }
        float opacity = ui_ease((ui.model->now - 500) / 180.f) * (1 - exit);
        ui_text(center, ui.portrait ? 228 : 123, CENTER, 12, ui_mix(ui.theme.bg, color, opacity), "%s",
                status ? status : TR(LV_SYMBOL_OK " HAT ready", "电池帽已连接"));
    }
    draw_mask(&stick_mark, center - 28, logo_y, ui_mix(ui.theme.bg, ui.theme.text, logo_in * (1 - exit)));
    draw_mask(&s3_mark, center - 28, logo_y + 16, ui_mix(ui.theme.bg, blue, logo_in * (1 - exit)));
    ui_text(center - 18, model_y, RIGHT, 20, ui_mix(ui.theme.bg, ui.theme.text, model_in * (1 - exit)), "HAT");
    ui_text(center - 12, model_y, LEFT, 20, ui_mix(ui.theme.bg, digits, model_in * (1 - exit)), "18650C");
    ui_text(center, name_y, CENTER, 16, ui_mix(ui.theme.bg, ui.theme.text, name_in * (1 - exit)), "CellScope");
}

void ui_guide_panel(void)
{
    int x                = ui.width / 2;
    int step             = ui.guide;
    const char *titles[] = {"CellScope", TR("Cell capacity", "标称容量"), TR("Controls", "按键操作")};
    ui_text(x, ui.portrait ? 29 : 14, CENTER, 16, ui.theme.text, "%s", titles[step]);
    for (int i = 0; i < 3; i++)
        ui_box(x - 28 + i * 20, ui.portrait ? 50 : 29, 16, 3, 1, i == step ? ui.theme.out : ui.theme.rail);
    if (step < 2) {
        int y = ui.portrait ? 100 : 55;
        ui_box(x - 58, y - 20, 116, 40, 9, ui.theme.surface);
        if (!step)
            ui_text(x, y, CENTER, 20, ui.theme.out, "%s", TR("English", "简体中文"));
        else
            ui_text(x, y, CENTER, 16, ui.theme.out, "%u mAh", ui.guide_mah);
        ui_text(x, ui.portrait ? 151 : 87, CENTER, 12, ui.theme.text, "%s", step ? "B   +100 mAh" : "B   EN / ZH");
        ui_text(x, ui.portrait ? 177 : 105, CENTER, 12, ui.theme.muted, "%s", TR("A   Next", "A   下一步"));
    } else {
        const char *tips[] = {TR("A   Next page", "A   下一页"), TR("B   Details", "B   详情"),
                              TR("Hold A   Home", "长按 A 主页"), TR("Hold B   Start", "长按 B 开始")};
        for (int i = 0; i < 4; i++)
            ui_text(x, (ui.portrait ? 84 : 45) + i * (ui.portrait ? 32 : 19), CENTER, 12,
                    i == 3 ? ui.theme.in : ui.theme.text, "%s", tips[i]);
    }
}
