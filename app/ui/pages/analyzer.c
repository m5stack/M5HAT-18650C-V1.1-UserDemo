#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *direction(const Report *r)
{
    return r->kind == RUN_IN ? TR("Charge", "充入") : TR("Discharge", "放出");
}

static void lab_message(const char *title, const char *hint)
{
    ui_text(ui.width / 2, ui.portrait ? 101 : 54, CENTER, 16, ui.theme.text, "%s", title);
    ui_text(ui.width / 2, ui.portrait ? 128 : 79, CENTER, 12, ui.theme.muted, "%s", hint);
}

static void lab_report(const Report *r, bool live)
{
    if (!r) {
        lab_message(TR("No reports", "暂无记录"), TR("Run a test", "请开始测试"));
        return;
    }
    char value[40];
    if (r->kind == RUN_FAULT) {
        snprintf(value, sizeof(value), "#%lu", (unsigned long)r->id);
        ui_detail(0, TR("Event", "事件"), value);
        ui_detail(1, TR("Status", "状态"), ui_states[r->status][ui.model->prefs.chinese]);
        snprintf(value, sizeof(value), "%u / %u", r->charge_fault, r->boost_fault);
        ui_detail(2, "CHG / OTG", value);
        if (r->start_v)
            snprintf(value, sizeof(value), "%.3f V", r->start_v);
        else
            strcpy(value, "--");
        ui_detail(3, TR("Voltage", "电压"), value);
        return;
    }
    const char *ends[] = {TR("Auto", "自动"), TR("Stopped", "已停止"), TR("Done", "已完成"),
                          TR("Interrupted", "已中断"), TR("Learned", "已学习")};
    unsigned seconds   = r->ms / 1000;
    snprintf(value, sizeof(value), "%s %02u:%02u:%02u", direction(r), seconds / 3600, seconds / 60 % 60, seconds % 60);
    if (ui.portrait || r->id >= 10000)
        snprintf(value, sizeof(value), "%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
    char name[40];
    if (live)
        snprintf(name, sizeof(name), "%s", ui.model->lab.manual ? TR("Test", "测试中") : TR("Auto", "自动"));
    else
        snprintf(name, sizeof(name), "#%lu", (unsigned long)r->id);
    if (ui.portrait || r->id >= 10000) {
        size_t len = strlen(name);
        snprintf(name + len, sizeof(name) - len, " %s", direction(r));
    }
    if (live && ui.model->lab.manual) {
        float glow = 0.6f + 0.3f * sinf((ui.model->now % 1200) * 0.005236f);
        ui_box(3, ui.portrait ? 48 : 29, 3, 12, 1, ui_mix(ui.theme.surface, ui.theme.in, glow));
    }
    ui_detail(0, name, value);
    snprintf(value, sizeof(value), "%.1f mAh", r->mah);
    ui_detail(1, live ? TR("Capacity", "容量") : ends[r->end], value);
    snprintf(value, sizeof(value), "%.3f Wh", r->wh);
    ui_detail(2, TR("Energy", "能量"), value);
    snprintf(value, sizeof(value), "%.0f / %.0f", report_mean(r), r->peak);
    ui_detail(3, TR("Avg / peak mA", "均值 / 峰值 mA"), value);
}

static void compare_runs(void)
{
    const Report *r    = report_find(ui.model, 0, ui.compare_kind);
    const Report *prev = report_find(ui.model, 1, ui.compare_kind);
    if (!prev) {
        lab_message(ui.compare_kind ? TR("Discharge", "放电对比") : TR("Charge", "充电对比"),
                    TR("Need 2 runs", "需要两次记录"));
        return;
    }
    char value[32];
    snprintf(value, sizeof(value), "#%lu / #%lu", (unsigned long)r->id, (unsigned long)prev->id);
    ui_detail(0, direction(r), value);
    snprintf(value, sizeof(value), "%.1f mAh", r->mah);
    ui_detail(1, TR("Latest", "最近"), value);
    snprintf(value, sizeof(value), "%.1f mAh", prev->mah);
    ui_detail(2, TR("Previous", "上次"), value);
    snprintf(value, sizeof(value), "%+.1f mAh", r->mah - prev->mah);
    ui_detail(3, TR("Change", "变化"), value);
}

void ui_analyzer(void)
{
    int view            = ui.option[LAB];
    const char *names[] = {TR("HEALTH", "电芯健康"),  TR("LIFETIME", "累计统计"), TR("ANALYZER", "分析仪"),
                           TR("REPORTS", "历史报告"), TR("COMPARE", "报告对比"),  TR("PROFILE", "电芯档案")};
    const Archive *archive = &ui.model->archive;
    const Profile *p       = &archive->cells[archive->selected];
    char name[32], value[40];
    snprintf(name, sizeof(name), "%s  C%u", names[view], archive->selected + 1);
    ui_header(view == REPORTS && ui.model->storage_error ? TR("Save error", "保存失败") : name);
    float progress = ui_ease((ui.model->now - ui.switched) / 180.f);
    int step       = (ui.width - 18) / LAB_VIEWS;
    for (int i = 0; i < LAB_VIEWS; i++) {
        ui_box(9 + i * step, ui.portrait ? 41 : 21, step - 3, 2, 1, i == view ? ui.theme.out : ui.theme.rail);
    }
    ui.lift += lroundf(4 * (1 - progress));
    ui.visibility *= 0.65f + 0.35f * progress;
    if (ui.blocked_until && (view == TEST || view == PROFILE)) {
        if (view == TEST)
            lab_message(TR("Check load", "请检查负载"), TR("Min. 20 mA", "至少 20 mA"));
        else if (ui.model->lab.manual)
            lab_message(TR("Stop test", "先停止测试"), TR("Analyzer", "分析仪"));
        else
            lab_message(TR("Remove load", "请移除负载"), TR("CHG/OTG off", "关充电和输出"));
        return;
    }
    switch (view) {
        case HEALTH: {
            bool stable            = p->steps >= 5 && p->spread <= 0.15f * p->resistance;
            const char *confidence = stable ? TR("High", "高") : TR("Low", "低");
            if (p->steps)
                snprintf(value, sizeof(value), "%.0f mOhm", p->resistance);
            else
                strcpy(value, "--");
            ui_detail(0, TR("DCIR est.", "内阻估算"), value);
            if (p->steps) snprintf(value, sizeof(value), "%s / %u", confidence, p->steps);
            ui_detail(1, TR("Trust / steps", "可信度 / 次数"), value);
            if (p->learned)
                snprintf(value, sizeof(value), "%.0f mAh", p->learned);
            else
                strcpy(value, "--");
            ui_detail(2, TR("Usable", "可用容量"), value);
            float fraction = p->learned / ui.model->capacity;
            if (p->learned)
                snprintf(value, sizeof(value), "%.1f %%", 100 * fraction);
            else if (ui.model->lab.qualified) {
                fraction = ui.model->lab.run.mah / ui.model->capacity;
                snprintf(value, sizeof(value), "%.0f %%", 100 * fraction);
            } else
                strcpy(value, TR("Full to low", "满电后放电"));
            ui_detail(3, p->learned ? TR("SOH est.", "健康度估算") : TR("Learning", "容量学习"), value);
            int span = ui.width - 20;
            int y    = ui.portrait ? 211 : 108;
            ui_box(10, y, span, 3, 1, ui.theme.rail);
            ui_box(10, y, lroundf(span * fminf(1, fraction) * progress), 3, 1, p->learned ? ui.theme.in : ui.theme.out);
            break;
        }
        case LIFETIME:
            for (int i = 0; i < 2; i++) {
                snprintf(value, sizeof(value), "%.1f mAh", ui.model->record.mah[i]);
                ui_detail(i * 2, i ? TR("OUT", "放出") : TR("IN", "充入"), value);
                snprintf(value, sizeof(value), "%.3f Wh", p->wh[i]);
                ui_detail(i * 2 + 1, i ? TR("OUT energy", "放出能量") : TR("IN energy", "充入能量"), value);
            }
            break;
        case TEST:
            if (!ui.model->lab.manual && ui.model->report_at && ui.model->now - ui.model->report_at < 2800 &&
                archive->count && archive->reports[0].kind != RUN_FAULT) {
                lab_report(&archive->reports[0], false);
            } else if (ui.model->lab.run.start_v)
                lab_report(&ui.model->lab.run, true);
            else
                lab_message(TR("Waiting", "等待电流"), TR("Min. 20 mA", "至少 20 mA"));
            break;
        case REPORTS:
            lab_report(report_find(ui.model, ui.report, -1), false);
            break;
        case COMPARE:
            compare_runs();
            break;
        case PROFILE:
            snprintf(value, sizeof(value), "C%u / %d", archive->selected + 1, PROFILES);
            ui_detail(0, TR("Active cell", "当前档案"), value);
            snprintf(value, sizeof(value), "%.0f mAh", ui.model->capacity);
            ui_detail(1, TR("Rated", "标称容量"), value);
            snprintf(value, sizeof(value), "%.2f", ui.model->record.mah[1] / ui.model->capacity);
            ui_detail(2, TR("Eq. cycles", "等效循环"), value);
            snprintf(value, sizeof(value), "%u", p->cycles_learned);
            ui_detail(3, TR("Learned runs", "学习次数"), value);
            break;
    }
}
