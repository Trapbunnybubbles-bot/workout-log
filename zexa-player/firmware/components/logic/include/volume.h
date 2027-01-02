// Volume steps. Pure logic.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define VOL_MAX     30
#define VOL_DEFAULT 18

int vol_clamp(int v);
// Attenuation in half-dB steps (0 at VOL_MAX, 1.5 dB per step), or -1 for mute at 0.
int vol_half_db(int v);
int vol_to_avrcp(int v);          // 0..127
int vol_from_avrcp(int a);
int32_t vol_gain_q15(int v);      // for headsets without a volume of their own

// Scale stereo samples, moving *gain towards target a little per frame (no clicks).
void vol_apply(int16_t *pcm, size_t frames, int32_t *gain_q15, int32_t target_q15);
