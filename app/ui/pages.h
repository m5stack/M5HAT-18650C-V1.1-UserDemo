#pragma once

#include "ui/state.h"

void ui_boot_title(float reveal);
void ui_guide_panel(void);
void ui_meter(float reveal);
void ui_trend(void);
void ui_totals(void);
const char *ui_fault_name(unsigned charge, unsigned boost);
const char *ui_charger_status(void);
void ui_cells(void);
void ui_analyzer(void);
