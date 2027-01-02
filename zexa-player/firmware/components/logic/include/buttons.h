// Debounce and press timing for the five buttons. Pure logic.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { BTN_PLAY, BTN_NEXT, BTN_PREV, BTN_VOLUP, BTN_VOLDN, BTN_COUNT } btn_id_t;

typedef enum {
    BTN_EV_NONE,
    BTN_EV_PLAY_SHORT,  // PLAY released before BTN_LONG_MS
    BTN_EV_PLAY_HINT,   // PLAY still held at BTN_LONG_MS: show what release will do
    BTN_EV_PLAY_LONG,   // PLAY released between BTN_LONG_MS and BTN_OFF_MS
    BTN_EV_PLAY_OFF,    // PLAY held for BTN_OFF_MS (sent while held; the release is silent)
    BTN_EV_NEXT,
    BTN_EV_PREV,
    BTN_EV_VOL_UP,      // also repeats while held
    BTN_EV_VOL_DOWN,
} btn_event_t;

// The long press acts on release, so holding on for "off" never toggles Bluetooth on the way.
#define BTN_DEBOUNCE_MS 30
#define BTN_LONG_MS     800
#define BTN_OFF_MS      3000
#define BTN_REPEAT_DELAY_MS 500
#define BTN_REPEAT_MS   120

#define BTN_MASK(id) (1u << (id))

typedef struct {
    uint32_t raw_since[BTN_COUNT];
    uint32_t pressed_at[BTN_COUNT];
    uint32_t repeat_at[BTN_COUNT];
    uint8_t raw, stable, swallowed;
    bool hint_sent;
} buttons_t;

// Buttons already down at init (for example the press that woke the board) are
// ignored until they are released.
void btn_init(buttons_t *b, uint32_t now_ms, uint8_t down_mask);

// Call every 10 ms or so with the buttons that read as pressed. Writes up to
// BTN_COUNT events and returns how many.
int btn_step(buttons_t *b, uint32_t now_ms, uint8_t down_mask, btn_event_t ev[BTN_COUNT]);
