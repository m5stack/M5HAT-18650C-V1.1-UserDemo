#pragma once

#include "model/types.h"
#include "model/charger.h"

typedef enum { SYS_ABOUT, SYS_CHECK, SYS_STORAGE, SYS_HISTORY, SYS_CELL, SYS_CAL, SYS_FACTORY, SYS_COUNT } SystemItem;
typedef enum { OP_IDLE, OP_PENDING, OP_OK, OP_ERROR } Operation;
typedef enum { LIGHT_AUTO, LIGHT_FULL, LIGHT_ECO } Light;
enum { SOUND_KEYS = 1, SOUND_EVENTS = 2, SOUND_ALARMS = 4 };
typedef struct {
    bool chinese, rotate;
    uint8_t volume;
    Light light;
    Options options;
} Preferences;
