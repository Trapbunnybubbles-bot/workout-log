// TLV320DAC3100 clock dividers with the PLL fed from BCLK. Pure maths.
// Limits are from the TI datasheet SLAS671C, cited in dac_pll.c by PDF page.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t p, r, j;      // PLL = BCLK * r * j / p; the fraction D stays 0
    uint8_t ndac, mdac;
    uint16_t dosr;
} dac_pll_t;

#define DAC_BCLK_PER_FRAME 64u   // two 32-bit slots

bool dac_pll_solve(uint32_t fs, dac_pll_t *out);
bool dac_pll_check(uint32_t fs, const dac_pll_t *c);   // every datasheet limit, exact rate

// The rate the DAC should run at for a given MP3 rate. Rates the PLL cannot
// take with margin (8 kHz needs BCLK right at the 512 kHz minimum) are doubled.
uint32_t dac_rate_for(uint32_t mp3_rate);
