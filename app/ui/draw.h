#pragma once

#include "ui/state.h"

float ui_ease(float t);
Color ui_mix(Color a, Color b, float ratio);
void ui_box(int x, int y, int w, int h, int radius, Color color);
void ui_line(int x, int y, int x2, int y2, int thickness, Color color);
const lv_font_t *ui_font(int size);
void ui_text(int x, int y, int align, int size, Color color, const char *format, ...);
float ui_value(Sample s, int metric);
void ui_reading(int metric, int x, int y, int size, Color color);
Color ui_cell_ink(float soc, Color normal);
void ui_header(const char *name);
void ui_detail(int row, const char *name, const char *content);
void ui_battery(int cx, int cy, float amount);
void ui_gauge(float reveal);
void ui_footer(void);
extern const char *const ui_states[][2];
extern const char *const ui_units[];
extern const char *const ui_metrics[][2];
extern const char *const ui_windows[];
