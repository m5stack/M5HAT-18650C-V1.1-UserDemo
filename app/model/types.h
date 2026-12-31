#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Model Model;

// The display scheduler keeps full refresh throughout the boot animation.
#define BOOT_MS 1800

typedef enum {
    IDLE,
    DISCHARGE,
    CHARGE,
    COMPLETE,
    LIMIT_REACHED,
    OTG_OUT,
    LOW_CELL,
    OVER_CURRENT,
    HIGH_CELL,
    LOST,
    FAULT,
    NO_CELL
} Status;
typedef struct {
    float volts, ma, watts;
    bool valid;
} Sample;
