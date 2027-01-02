#include "handover.h"

void ho_init(handover_t *h, uint32_t now, bool usb)
{
    *h = (handover_t){ .state = HO_BOOT, .since = now, .raw_since = now, .raw = usb };
}

void ho_sleep(handover_t *h) { h->want_sleep = true; }
void ho_power_cycle(handover_t *h) { h->want_cycle = true; }

ho_out_t ho_outputs(ho_state_t s)
{
    return (ho_out_t){
        .sd_power = s == HO_DETACH || s == HO_ON || s == HO_PLAYER || s == HO_USB,
        .reader_run = s == HO_USB,
        .player_card = s == HO_PLAYER,
    };
}

bool ho_stuck(const handover_t *h, uint32_t now)
{
    return h->state == HO_DETACH && (uint32_t)(now - h->since) >= HO_STUCK_MS;
}

ho_out_t ho_step(handover_t *h, uint32_t now, bool usb, bool detached)
{
    if (usb != h->raw) {
        h->raw = usb;
        h->raw_since = now;
    }
    if ((uint32_t)(now - h->raw_since) >= HO_DEBOUNCE_MS) {
        h->usb = h->raw;
        h->usb_known = true;
    }

    const uint32_t t = now - h->since;
    ho_state_t next = h->state;
    switch (h->state) {
    case HO_BOOT:
        if (h->usb_known || h->want_sleep) next = HO_OFF;   // a warm restart may find the rail charged
        break;
    case HO_PLAYER:
        if (h->usb || h->want_sleep || h->want_cycle) next = HO_DETACH;
        break;
    case HO_USB:                                            // a card swap is the computer's business
        h->want_cycle = false;
        if (!h->usb || h->want_sleep) next = HO_DETACH;
        break;
    case HO_DETACH:
        if (detached && t >= HO_RESET_MS) next = HO_OFF;
        break;
    case HO_OFF:
        h->want_cycle = false;
        if (h->want_sleep) next = HO_SLEEP;
        else if (t >= HO_OFF_MS) next = HO_ON;
        break;
    case HO_ON:
        if (h->want_sleep) next = HO_OFF;
        else if (t >= HO_ON_MS) next = h->usb ? HO_USB : HO_PLAYER;
        break;
    case HO_SLEEP:
        break;
    }
    if (next != h->state) {
        h->state = next;
        h->since = now;
    }
    return ho_outputs(h->state);
}
