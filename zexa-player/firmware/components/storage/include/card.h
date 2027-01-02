// microSD card: mount, unmount, list. Player task only.
#pragma once
#include "esp_err.h"
#include "playlist.h"
#include <stdbool.h>

#define CARD_ROOT "/sd"

esp_err_t card_mount(void);      // +3V3SD must be on and the reader in reset
void card_unmount(void);         // always ends with the card pins floating
bool card_mounted(void);
esp_err_t card_scan(playlist_t *pl);
