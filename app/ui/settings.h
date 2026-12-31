#pragma once

#include "ui/state.h"

const char *ui_cal_name(int item);
bool ui_cal_adjustable(void);
void ui_calibration_panel(void);
void ui_system_panel(void);
void ui_track_charger(uint32_t elapsed);
void ui_charger_panel(void);
float ui_wrap_progress(void);
void ui_menu_focus(int top, int pitch, int count);
void ui_settings(void);
void ui_menu_action(void);
