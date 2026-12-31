#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>

void ui_totals(void)
{
    ui_header(TR("SESSION", "本次统计"));
    Totals *stats    = &ui.model->totals;
    unsigned seconds = stats->seconds;
    if (!ui.portrait) ui_text(10, 34, LEFT, 12, ui.theme.muted, TR("TIME", "时长"));
    ui_text(ui.portrait ? 67 : 230, ui.portrait ? 56 : 34, ui.portrait ? CENTER : RIGHT, 16, ui.theme.text,
            "%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
    bool energy = ui.option[TOTALS];
    for (int i = 0; i < 2; i++) {
        int x = ui.portrait ? 67 : 63 + i * 114;
        int y = ui.portrait ? 72 + i * 53 : 46;
        ui_box(x - 54, y, 108, ui.portrait ? 47 : 41, 6, ui.theme.surface);
        const char *direction = i ? TR("OUT", "放出") : TR("IN", "充入");
        ui_text(x, y + 10, CENTER, 12, i ? ui.theme.out : ui.theme.in, "%s / %s", direction, energy ? "Wh" : "mAh");
        double val = energy ? stats->wh[i] : stats->mah[i];
        ui_text(x, y + 28 + lroundf(3 * (1 - ui_ease((ui.model->now - ui.switched) / 200.f))), CENTER, 20,
                ui.theme.text,
                val > 1000 ? "%.1f"
                : energy   ? "%.4f"
                           : "%.2f",
                val);
    }
    if (ui.model->reset_at && ui.model->now - ui.model->reset_at < 1100)
        ui_text(ui.width / 2, ui.height - 35, CENTER, 12, ui.theme.in, TR("Session cleared", "已清零"));
    else {
        ui_text(ui.portrait ? 67 : 10, ui.portrait ? 185 : 100, ui.portrait ? CENTER : LEFT, 12, ui.theme.muted,
                TR("PEAK OUT", "放电峰值"));
        ui_text(ui.portrait ? 67 : 230, ui.portrait ? 203 : 100, ui.portrait ? CENTER : RIGHT, 14, ui.theme.text,
                "%.1f mA", stats->peak);
    }
}
