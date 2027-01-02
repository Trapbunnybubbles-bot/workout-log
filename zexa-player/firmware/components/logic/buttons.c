#include "buttons.h"
#include <string.h>

void btn_init(buttons_t *b, uint32_t now, uint8_t down)
{
    memset(b, 0, sizeof(*b));
    b->raw = b->stable = b->swallowed = down;
    for (int i = 0; i < BTN_COUNT; i++) b->raw_since[i] = now;
}

static btn_event_t press_event(int id)
{
    switch (id) {
    case BTN_NEXT:  return BTN_EV_NEXT;
    case BTN_PREV:  return BTN_EV_PREV;
    case BTN_VOLUP: return BTN_EV_VOL_UP;
    case BTN_VOLDN: return BTN_EV_VOL_DOWN;
    default:        return BTN_EV_NONE;
    }
}

int btn_step(buttons_t *b, uint32_t now, uint8_t down, btn_event_t ev[BTN_COUNT])
{
    int n = 0;
    for (int i = 0; i < BTN_COUNT; i++) {
        const uint8_t m = BTN_MASK(i);
        btn_event_t e = BTN_EV_NONE;

        if ((down ^ b->raw) & m) {
            b->raw ^= m;
            b->raw_since[i] = now;
        }
        const bool settled = (uint32_t)(now - b->raw_since[i]) >= BTN_DEBOUNCE_MS;

        if (settled && ((b->raw ^ b->stable) & m)) {
            b->stable ^= m;
            if (b->stable & m) {
                b->pressed_at[i] = now;
                b->repeat_at[i] = now + BTN_REPEAT_DELAY_MS;
                if (i == BTN_PLAY) b->hint_sent = false;
                e = press_event(i);
            } else if (b->swallowed & m) {
                b->swallowed &= (uint8_t)~m;
            } else if (i == BTN_PLAY) {
                e = (uint32_t)(now - b->pressed_at[i]) < BTN_LONG_MS ? BTN_EV_PLAY_SHORT
                                                                    : BTN_EV_PLAY_LONG;
            }
        } else if ((b->stable & m) && !(b->swallowed & m)) {
            const uint32_t held = now - b->pressed_at[i];
            if (i == BTN_PLAY) {
                if (held >= BTN_OFF_MS) {
                    e = BTN_EV_PLAY_OFF;
                    b->swallowed |= m;
                } else if (held >= BTN_LONG_MS && !b->hint_sent) {
                    e = BTN_EV_PLAY_HINT;
                    b->hint_sent = true;
                }
            } else if ((i == BTN_VOLUP || i == BTN_VOLDN) && (int32_t)(now - b->repeat_at[i]) >= 0) {
                b->repeat_at[i] = now + BTN_REPEAT_MS;
                e = press_event(i);
            }
        }
        if (e != BTN_EV_NONE) ev[n++] = e;
    }
    return n;
}
