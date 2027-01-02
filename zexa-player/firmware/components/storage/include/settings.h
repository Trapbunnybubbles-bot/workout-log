// Values kept over power-off, in NVS. Safe from any task.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SETTINGS_PATH_MAX 400

typedef struct {
    uint8_t vol_jack, vol_bt;
    bool bt_on;                  // reconnect at boot
    bool bt_known;
    uint8_t bt_addr[6];
} settings_t;

esp_err_t settings_init(void);
settings_t settings_load(void);
esp_err_t settings_save(const settings_t *s);          // writes only what changed

// Where playback stopped.
bool settings_load_track(char *path, size_t size, uint32_t *offset, uint32_t *ms);
esp_err_t settings_save_track(const char *path, uint32_t offset, uint32_t ms);
