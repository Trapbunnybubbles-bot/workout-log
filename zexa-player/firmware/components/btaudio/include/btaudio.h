// Bluetooth A2DP source: finds, connects and feeds one headset.
// Everything except bt_pcm_write() and bt_has_volume() belongs to the main task.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BT_PCM_RATE 44100

typedef enum { BT_STATE_OFF, BT_STATE_SCANNING, BT_STATE_CONNECTING, BT_STATE_CONNECTED } bt_state_t;

typedef enum {
    BT_EV_CONNECTED,    // addr
    BT_EV_LOST,         // link dropped; it is being tried again
    BT_EV_FAILED,       // gave up: call bt_stop()
    BT_EV_PLAY, BT_EV_PAUSE, BT_EV_NEXT, BT_EV_PREV,   // buttons on the headset
    BT_EV_VOLUME,       // value 0..127: changed on the headset
} bt_event_type_t;

typedef struct {
    bt_event_type_t type;
    int value;
    uint8_t addr[6];
} bt_event_t;

// scan: look for a headset in pairing mode first, then fall back to known.
// known may be NULL. Takes about a second.
esp_err_t bt_start(const uint8_t known[6], bool scan);
void bt_stop(void);                              // up to about 4 s; frees all Bluetooth memory
bool bt_poll(uint32_t now_ms, bt_event_t *ev);   // call often; true if ev was filled
bt_state_t bt_state(void);
void bt_set_volume(int avrcp_volume);            // 0..127
bool bt_has_volume(void);                        // the headset sets its own volume

// Queue 44.1 kHz stereo. Returns frames taken before the timeout.
size_t bt_pcm_write(const int16_t *stereo, size_t frames, uint32_t timeout_ms);
