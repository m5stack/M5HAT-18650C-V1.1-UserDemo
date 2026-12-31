#pragma once

#include "model/types.h"

#define WIDTH   240
#define HEIGHT  135
#define HOLD_MS 850

typedef enum { MONITOR, TREND, TOTALS, CELLS, LAB, PAGES } Page;
enum { HEALTH, LIFETIME, TEST, REPORTS, COMPARE, PROFILE, LAB_VIEWS };

void ui_init(Model *m, int style);
void ui_style(int style);
void ui_key(int key, bool down);
void ui_cancel_keys(void);
void ui_tick(void);
bool ui_menu_cached(void);
void ui_compose_menu(uint16_t *pixels);
