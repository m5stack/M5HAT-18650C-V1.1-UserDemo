#include "ui/state.h"
#include "ui/draw.h"
#include "ui/pages.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const Bucket *bucket(const Trace *trace, int i)
{
    return &trace->points[(trace->head + HISTORY + 1 - trace->count + i) % HISTORY];
}

static void update_trend(Trend *p, const Trace *trace, int metric)
{
    bool reset = p->window != ui.window || p->metric != metric || p->smooth != ui.smooth || !p->valid;
    if (reset || p->revision != trace->revision || p->count != trace->count) {
        p->metric        = metric;
        p->window        = ui.window;
        p->smooth        = ui.smooth;
        p->revision      = trace->revision;
        p->count         = trace->count;
        p->valid         = 0;
        double sum       = 0;
        unsigned samples = 0;
        bool join        = false;
        for (int i = 0; i < trace->count; i++) {
            const Bucket *b = bucket(trace, i);
            if (!b->samples) {
                join = false;
                continue;
            }
            float v = b->mean[metric];
            if (ui.smooth && join && !b->gap) v = 0.35f * v + 0.65f * p->values[i - 1];
            p->values[i] = v;
            join         = !b->gap;
            float low    = ui.smooth ? v : b->low[metric];
            float high   = ui.smooth ? v : b->high[metric];
            if (!p->valid || low < p->low) {
                p->low    = low;
                p->lowest = i;
            }
            if (!p->valid || high > p->high) {
                p->high    = high;
                p->highest = i;
            }
            sum += (double)v * b->samples;
            samples += b->samples;
            p->valid++;
        }
        if (!samples) return;
        p->average                    = (float)(sum / samples);
        static const float min_span[] = {1.f, 0.005f, 0.004f};
        float center                  = (p->low + p->high) * 0.5f;
        float half                    = fmaxf(min_span[metric] * 0.5f, (p->high - p->low) * 0.625f);
        float bottom = center - half, top = center + half;
        if (reset || bottom != p->target_bottom || top != p->target_top) {
            p->from_bottom   = reset ? bottom : fminf(bottom, p->bottom);
            p->from_top      = reset ? top : fmaxf(top, p->top);
            p->target_bottom = bottom;
            p->target_top    = top;
            p->scaled_at     = ui.model->now;
        }
    }
    float t   = ui_ease((ui.model->now - p->scaled_at) / 320.f);
    p->bottom = p->target_bottom + (1 - t) * (p->from_bottom - p->target_bottom);
    p->top    = p->target_top + (1 - t) * (p->from_top - p->target_top);
}

static void area_fill(int x, int y, int w, int h, Color color)
{
    if (h <= 0 || w <= 0) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_grad.dir            = LV_GRAD_DIR_VER;
    d.bg_grad.stops[0].color = lv_color_hex(ui_mix(ui.theme.bg, color, 0.58f * ui.visibility));
    d.bg_grad.stops[1].color = lv_color_hex(ui_mix(ui.theme.bg, color, 0.06f * ui.visibility));
    d.bg_grad.stops[0].opa = d.bg_grad.stops[1].opa = LV_OPA_COVER;
    lv_area_t area = {x + ui.offset, y + ui.lift, x + ui.offset + w - 1, y + ui.lift + h - 1};
    lv_draw_rect(ui.layer, &d, &area);
}

static int graph_x(int index, int count, int left)
{
    int right = ui.width - 8;
    return count < 2 ? right : left + lroundf((float)(right - left) * index / (count - 1));
}

static void axis_label(char *out, size_t capacity, float value, int digits)
{
    snprintf(out, capacity, "%.*f", digits, value);
    if (out[0] == '-' && strspn(out + 1, "0.") == strlen(out + 1)) memmove(out, out + 1, strlen(out));
}

void ui_trend(void)
{
    int metric         = ui.option[TREND];
    const Trace *trace = ui.paused ? &ui.frozen : &ui.model->traces[ui.window];
    Trend *p           = &ui.trend;
    update_trend(p, trace, metric);
    ui_header(ui_metrics[metric][ui.model->prefs.chinese]);
    if (!p->valid) {
        ui_text(ui.width / 2, ui.height / 2, CENTER, 12, ui.theme.muted, TR("Waiting for data", "等待采样"));
        return;
    }
    int top = ui.portrait ? 75 : 50, h = ui.portrait ? 63 : 24;
    int row     = ui.portrait ? 55 : 34;
    int label_y = ui.portrait ? 153 : row;
    Color ink   = metric == 1 ? ui.theme.warn : ui.accent;
    char caption[32];
    if (ui.paused) {
        unsigned ago = (trace->count - 1 - ui.cursor) * trace_ms[ui.window];
        if (ago)
            snprintf(caption, sizeof(caption), "-%.1fs", ago / 1000.f);
        else
            snprintf(caption, sizeof(caption), "0s");
        if (bucket(trace, ui.cursor)->samples)
            ui_text(ui.width - 10, row, RIGHT, 16, ink, metric == 0 ? "%+.1f %s" : "%.3f %s", p->values[ui.cursor],
                    ui_units[metric]);
        else
            ui_text(ui.width - 10, row, RIGHT, 16, ui.theme.muted, "--");
    } else {
        ui_reading(metric, ui.width - 37, row, 20, ink);
        if (metric == 1)
            snprintf(caption, sizeof(caption), "dV %.0fmV", 1000 * (p->high - p->low));
        else if (metric == 2)
            snprintf(caption, sizeof(caption), "%.3fWh", ui.model->totals.wh[0] + ui.model->totals.wh[1]);
        else
            snprintf(caption, sizeof(caption), "A+B %s", LV_SYMBOL_PAUSE);
    }
    char duration[16];
    const char *span = ui_windows[ui.window];
    if (trace->count < (ui.window == 0 ? 100 : HISTORY)) {
        unsigned ms = (trace->count - 1) * trace_ms[ui.window];
        if (ms < 10000)
            snprintf(duration, sizeof(duration), "%.1fs", ms / 1000.f);
        else if (ms < 60000)
            snprintf(duration, sizeof(duration), "%us", ms / 1000);
        else
            snprintf(duration, sizeof(duration), "%um", ms / 60000);
        span = duration;
    }
    ui_text(8, label_y, LEFT, 12, ui.theme.muted, "%s%s", span, ui.smooth ? " ~" : "");
    ui_text(ui.portrait ? 127 : 53, label_y, ui.portrait ? RIGHT : LEFT, 12, ink, "%s", caption);
    float scale    = h / (p->top - p->bottom);
    float progress = ui_ease((ui.model->now - ui.switched) / 240.f);
    int digits     = metric == 0 ? (p->top - p->bottom < 20 ? 1 : 0) : 3;
    char upper[16], lower[16];
    axis_label(upper, sizeof(upper), p->top, digits);
    axis_label(lower, sizeof(lower), p->bottom, digits);
    lv_point_t upper_size, lower_size;
    lv_text_get_size(&upper_size, upper, ui_font(12), 0, 0, 100, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&lower_size, lower, ui_font(12), 0, 0, 100, LV_TEXT_FLAG_NONE);
    int left    = LV_MAX(upper_size.x, lower_size.x) + 12;
    int span_px = ui.width - left - 8;
    ui_text(left - 7, top, RIGHT, 12, ui.theme.muted, "%s", upper);
    ui_text(left - 7, top + h, RIGHT, 12, ui.theme.muted, "%s", lower);
    for (int i = 0; i <= 4; i++) ui_box(left + i * span_px / 4, top, 1, h, 0, ui.theme.surface);
    for (int i = 0; i < 3; i++) ui_box(left - 2, top + i * h / 2, span_px + 3, 1, 0, ui.theme.rail);
    int zero = top + lroundf(p->top * scale);
    int px = 0, py = 0;
    bool join = false;
    for (int i = 0; i < trace->count; ++i) {
        const Bucket *b = bucket(trace, i);
        if (!b->samples) {
            join = false;
            continue;
        }
        float v       = p->values[i];
        int x         = graph_x(i, trace->count, left);
        float to      = (p->top - v) * scale / h;
        ui.graph_y[i] = ui.graph_from[i] + (to - ui.graph_from[i]) * progress;
        int y         = top + lroundf(h * ui.graph_y[i]);
        Color color   = metric == 1 ? ui.theme.warn : v < 0 ? ui.theme.in : ui.theme.out;
        if (metric == 2 && join && !b->gap && x > px) {
            // Follow the segment, including the correct sign on either side of zero.
            for (int col = px; col < x;) {
                int edge = py + (y - py) * (col - px) / (x - px);
                int end  = col + 1;
                while (end < x && py + (y - py) * (end - px) / (x - px) == edge) ++end;
                Color fill = edge > zero ? ui.theme.in : ui.theme.out;
                area_fill(col, edge + 1, end - col, top + h - edge, fill);
                col = end;
            }
        }
        if (join && !b->gap) {
            if (metric != 1 && (v < 0) != (p->values[i - 1] < 0) && y != py && progress == 1) {
                int cross = px + (x - px) * (zero - py) / (y - py);
                ui_line(px, py, cross, zero, 1, v < 0 ? ui.theme.out : ui.theme.in);
                ui_line(cross, zero, x, y, 1, color);
            } else
                ui_line(px, py, x, y, trace->count > 70 ? 1 : 2, color);
        } else
            ui_box(x, y, 1, 1, 0, color);
        if (!ui.smooth && progress == 1 && (b->high[metric] - b->low[metric]) * scale > 2) {
            int hi = top + lroundf((p->top - b->high[metric]) * scale);
            int lo = top + lroundf((p->top - b->low[metric]) * scale);
            ui_box(x, hi, 1, lo - hi + 1, 0, ui_mix(ui.theme.bg, color, 0.48f));
        }
        join = !b->gap;
        px   = x;
        py   = y;
    }
    if (metric) {
        unsigned mv = ui.paused ? ui.frozen_target : ui.model->charger.voltage_mv;
        float ref   = metric == 1 ? mv / 1000.f : p->average;
        int y       = top + lroundf((p->top - ref) * scale);
        if ((metric == 2 || mv) && ref >= p->bottom && ref <= p->top) {
            for (int x = left; x < ui.width - 9; x += 8)
                ui_box(x, y, 4, 1, 0, metric == 1 ? ui.theme.in : ui.theme.text);
        }
    }
    // Paint the zero reference over the power fill. Keep a single-polarity trace zoomed in.
    if (metric != 1 && zero >= top && zero <= top + h) {
        for (int col = left; col < ui.width - 8; col += 6) ui_box(col, zero, 3, 1, 0, ui.theme.muted);
        if (zero - top >= 14 && top + h - zero >= 14) ui_text(left - 7, zero, RIGHT, 12, ui.theme.text, "0");
    }
    if (progress == 1 && p->high > p->low) {
        int peak = graph_x(p->highest, p->count, left), valley = graph_x(p->lowest, p->count, left);
        int high_y = top + lroundf((p->top - p->high) * scale);
        int low_y  = top + lroundf((p->top - p->low) * scale);
        ui_box(peak - 3, high_y - 3, 7, 7, 4, ui.theme.warn);
        ui_box(peak - 1, high_y - 1, 3, 3, 2, ui.theme.bg);
        ui_box(valley - 2, low_y - 2, 5, 5, 2, ui.theme.in);
    }
    if (ui.paused) {
        int x = graph_x(ui.cursor, trace->count, left);
        ui_box(x, top - 2, 1, h + 4, 0, ui.theme.text);
        if (bucket(trace, ui.cursor)->samples)
            ui_box(x - 3, top + lroundf(h * ui.graph_y[ui.cursor]) - 3, 7, 7, 4, ui.theme.text);
    } else if (join)
        ui_box(px - 2, py - 2, 5, 5, 3, ui.theme.text);
    float values[]       = {p->low, p->average, p->high};
    const char *labels[] = {TR("MIN", "最低"), TR("AVG", "平均"), TR("MAX", "最高")};
    for (int i = 0; i < 3; i++) {
        int x           = 42 + i * 78;
        int y           = 170 + i * 19;
        Color label_ink = i == 0 ? ui.theme.in : i == 2 ? ui.theme.warn : ui.theme.muted;
        ui_text(ui.portrait ? 10 : x, ui.portrait ? y : 88, ui.portrait ? LEFT : CENTER, 12, label_ink, "%s",
                labels[i]);
        ui_text(ui.portrait ? 125 : x, ui.portrait ? y : 104, ui.portrait ? RIGHT : CENTER, ui.portrait ? 14 : 12,
                ui.theme.text, metric == 0 ? "%.1f" : "%.3f", values[i]);
    }
}
