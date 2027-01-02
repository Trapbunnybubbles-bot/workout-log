// The player task: owns the card's file system, the decoder and the DAC.
// The main task sends commands and reads the status.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SINK_NONE,          // silent, DAC off
    SINK_JACK,
    SINK_BT_WAIT,       // DAC off, waiting for the headset
    SINK_BT,
} player_sink_t;

typedef enum { CARD_ABSENT, CARD_LOADING, CARD_READY, CARD_UNREADABLE } player_card_t;

typedef struct {
    player_card_t card;
    bool playing;
    int track, tracks;              // 0-based index, count
    uint32_t elapsed_ms, total_ms;
    char title[128];                // UTF-8 file name without ".mp3"
    uint32_t title_id;              // changes with the title
    bool list_full;                 // the card has more than fits
    bool nothing_playable;          // every track failed
    bool dac_fault;
    bool card_error;                // the card stopped answering: cycle its power
    int update_percent;             // -1: no update running
    bool update_ready;              // restart now
    bool update_rejected;
    bool update_needs_battery;
} player_status_t;

esp_err_t player_start(int vol_jack, int vol_bt);
player_status_t player_status(void);

void player_play_pause(void);
void player_play(bool on);
void player_next(void);
void player_prev(void);
void player_set_sink(player_sink_t sink);
void player_set_volume(int vol_jack, int vol_bt);

// attach: mount, install an update if there is one and update_ok, list the tracks.
// Otherwise: save the place, unmount, float the pins.
void player_card(bool attach, bool update_ok);
bool player_card_detached(void);    // the last request was "detach" and it is complete
bool player_idle(void);             // every command sent so far has been carried out
