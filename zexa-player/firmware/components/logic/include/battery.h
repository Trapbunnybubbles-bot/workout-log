// Battery percentage and low-battery decisions. Pure logic.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// ASSUMED: a generic 1S 4.2 V LiPo curve, because the cell is not chosen yet (SPEC.md).
int batt_percent(int mv);

typedef enum { BATT_OK, BATT_LOW, BATT_EMPTY } batt_level_t;

#define BATT_LOW_MV      3550
#define BATT_EMPTY_MV    3400   // leaves the 3.3 V regulators a little headroom under load
#define BATT_HYST_MV     80
#define BATT_EMPTY_MS    10000  // must stay below for this long, so a load dip does not switch off

typedef struct {
    int mv;                 // smoothed
    batt_level_t level;
    uint32_t below_since;
    bool below, valid;
} battery_t;

void batt_init(battery_t *b);
// On USB power the level is always BATT_OK.
batt_level_t batt_update(battery_t *b, uint32_t now_ms, int mv, bool usb);
