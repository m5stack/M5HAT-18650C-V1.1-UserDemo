#pragma once

#include "ui/ui.h"
#include "model/model.h"
#include <lvgl.h>

typedef uint32_t Color;
typedef struct {
    Color bg, surface, rail, text, muted, out, in, warn, bad;
    int duration;
} Theme;

#define TR(en, zh) (ui.model->prefs.chinese ? (zh) : (en))
// Both ports flush a complete RGB565 frame. Render each page once per transition.
enum { MENU_MS = 306, KEY_STRIP = 21 };
typedef enum { SLIDE_IDLE, SLIDE_SOURCE, SLIDE_TARGET, SLIDE_MOVING } SlideStage;
typedef struct {
    uint16_t *pixels;
    SlideStage stage;
    uint32_t start;
    bool portrait, horizontal;
    int from, to;
} Slide;
typedef struct {
    int metric, window, count, valid, lowest, highest;
    uint32_t revision, scaled_at;
    float values[HISTORY];
    bool smooth;
    float low, high, average;
    float bottom, top, from_bottom, from_top, target_bottom, target_top;
} Trend;

typedef struct {
    int style, target, option[PAGES], held;
    unsigned report, compare_kind;
    Trend trend;
    Trace frozen;
    int window, cursor;
    bool paused, smooth, plot_menu, extra_menu, chord, last_portrait;
    unsigned frozen_target;
    float shown[3], pulse, flow, menu_from;
    int previous_percent, percent;
    uint32_t roll_at;
    bool have_reading;
    uint32_t layout_at, chord_at, released[2], icon_at[2];
    const char *icons[2];
    float origin, position, level, flash, graph_from[HISTORY], graph_y[HISTORY];
    uint32_t moved, switched, pressed, last, changed;
    Status previous;
    bool consumed, skip_boot, settings, charging_menu;
    uint32_t blocked_until;
    bool confirm_otg, volume_edit, cal_menu, cal_edit;
    bool system_menu, system_detail;
    unsigned guide, guide_mah;
    int reference, step;
    uint32_t volume_idle, repeat_at, preview_at;
    uint8_t volume_start;
    float volume_bar;
    int row;
    float row_y, key_depth[2];
    uint32_t wrap_at, rotated_at;
    bool wrapping, rotating;
    unsigned limits[3], previous_limits[3];
    uint32_t limit_at[3];
    float switches[2];
    bool limits_ready;
    uint32_t menu_at;
    Model *model;
    Slide slide;
    Theme theme;
    lv_layer_t *layer;
    int width, height, offset, lift;
    bool portrait;
    float visibility;
    Color accent;
} UiState;

// Owned by the LVGL task. The DMA completion callback never mutates this state.
extern UiState ui;

enum { LEFT, CENTER, RIGHT };
enum { CELL_VIEWS = 7 };
