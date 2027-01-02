// TLV320DAC3100 headphone output over I2S. Use from one task only (the player),
// except dac_probe(), which runs before that task exists.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Loudest setting: the chip gives 0.707 Vrms at full scale (SLAS671C PDF p. 8), and the
// analogue volume is fixed this far below it: about 0.22 Vrms, 1.6 mW into 32 ohm.
#define DAC_CAP_DB 10

esp_err_t dac_probe(void);                 // resets the chip, checks it answers, back in reset
esp_err_t dac_open(uint32_t rate, int volume);   // takes about 2 s: slow, silent power-up. Starts muted.
void dac_close(void);                      // quiet power-down, then held in reset
bool dac_is_open(void);
esp_err_t dac_set_rate(uint32_t rate);     // no-op if unchanged; leaves it muted if changed
esp_err_t dac_set_volume(int volume);      // 0..VOL_MAX, soft-stepped by the chip
esp_err_t dac_mute(bool mute);
// Returns frames taken, less than asked on a timeout; < 0 on error.
int dac_write(const int16_t *stereo, size_t frames, uint32_t timeout_ms);
