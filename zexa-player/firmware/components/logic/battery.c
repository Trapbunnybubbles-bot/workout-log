#include "battery.h"

int batt_percent(int mv)
{
    static const struct { short mv, pct; } t[] = {
        { 3400, 0 }, { 3550, 8 }, { 3650, 18 }, { 3700, 28 }, { 3750, 42 }, { 3800, 54 },
        { 3850, 63 }, { 3900, 71 }, { 4000, 84 }, { 4100, 94 }, { 4170, 100 },
    };
    const int n = sizeof(t) / sizeof(t[0]);
    if (mv <= t[0].mv) return 0;
    for (int i = 1; i < n; i++)
        if (mv < t[i].mv)
            return t[i - 1].pct + (mv - t[i - 1].mv) * (t[i].pct - t[i - 1].pct) / (t[i].mv - t[i - 1].mv);
    return 100;
}

void batt_init(battery_t *b) { *b = (battery_t){ 0 }; }

batt_level_t batt_update(battery_t *b, uint32_t now, int mv, bool usb)
{
    b->mv = b->valid ? (b->mv * 3 + mv) / 4 : mv;
    b->valid = true;
    if (usb) {
        b->below = false;
        return b->level = BATT_OK;
    }
    if (b->mv < BATT_EMPTY_MV) {
        if (!b->below) b->below_since = now;
        b->below = true;
        if ((uint32_t)(now - b->below_since) >= BATT_EMPTY_MS) b->level = BATT_EMPTY;
    } else {
        b->below = false;
    }
    if (b->level == BATT_OK && b->mv < BATT_LOW_MV) b->level = BATT_LOW;
    else if (b->level == BATT_LOW && b->mv >= BATT_LOW_MV + BATT_HYST_MV) b->level = BATT_OK;
    return b->level;       // BATT_EMPTY stays until restart
}
