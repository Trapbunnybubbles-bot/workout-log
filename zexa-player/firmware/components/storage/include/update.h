// Firmware update from CARD_ROOT/zexa.bin, and the check after it.
#pragma once
#include "esp_err.h"
#include <stdbool.h>

typedef enum { UPDATE_NONE, UPDATE_READY, UPDATE_REJECTED } update_result_t;

// Player task, card mounted. Renames the file to zexa.old, writes the other slot and
// verifies it (a bad file ends up as zexa.bad). UPDATE_READY: restart to run it.
// progress gets 0..100.
update_result_t update_from_card(void (*progress)(int percent));

bool update_pending_check(void);       // this is the first start of a new image
void update_accept(void);
void update_reject(void);              // back to the previous image; restarts
