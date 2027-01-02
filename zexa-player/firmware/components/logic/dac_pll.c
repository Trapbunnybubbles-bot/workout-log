#include "dac_pll.h"

// SLAS671C p.55: with D = 0, 512 kHz <= PLL_CLKIN/P <= 20 MHz, 80 MHz <= PLL <= 110 MHz,
//                4 <= R*J <= 259. (D != 0 needs PLL_CLKIN >= 10 MHz, which BCLK never is.)
// p.54: R 1..16, J 1..63. Table 6-27: DAC_CLK <= 49.152 MHz, DAC_MOD_CLK <= 6.758 MHz.
// p.48: 2.8 MHz < DOSR*fS < 6.2 MHz, and MDAC*DOSR/32 >= RC.
// p.47: interpolation filter A needs DOSR a multiple of 8.
#define PLL_MIN      80000000u
#define PLL_MAX     110000000u
#define PLL_AIM      84000000u   // TI's own examples (Table 6-28) sit at 84.67 to 86.02 MHz
#define RC_PRB_P1    8u          // Table 6-11: PRB_P1, stereo, filter A, resource class 8

bool dac_pll_check(uint32_t fs, const dac_pll_t *c)
{
    const uint64_t bclk = (uint64_t)fs * DAC_BCLK_PER_FRAME;
    const uint32_t rj = (uint32_t)c->r * c->j;
    const uint64_t pll = bclk * rj;
    const uint64_t mod = (uint64_t)c->dosr * fs;
    if (c->p != 1 || c->r < 1 || c->r > 16 || c->j < 1 || c->j > 63 || rj < 4 || rj > 259) return false;
    if (bclk < 512000 || bclk > 20000000 || pll < PLL_MIN || pll > PLL_MAX) return false;
    if (c->ndac < 1 || c->ndac > 127 || c->mdac < 1 || c->mdac > 127) return false;
    if (c->dosr % 8 || c->dosr > 1016 || mod <= 2800000 || mod >= 6200000) return false;
    if (pll / c->ndac > 49152000u || (uint32_t)c->mdac * c->dosr / 32 < RC_PRB_P1) return false;
    return pll == (uint64_t)fs * c->dosr * c->mdac * c->ndac;
}

bool dac_pll_solve(uint32_t fs, dac_pll_t *out)
{
    if (fs == 0 || fs > 48000) return false;
    const uint32_t bclk = fs * DAC_BCLK_PER_FRAME;
    for (uint32_t k = PLL_AIM / bclk; k <= 259 && (uint64_t)k * bclk <= PLL_MAX; k++) {
        for (uint32_t dosr = 128; dosr <= 512; dosr *= 2) {
            if ((k * DAC_BCLK_PER_FRAME) % dosr) continue;
            const uint32_t div = k * DAC_BCLK_PER_FRAME / dosr;      // NDAC * MDAC
            for (uint32_t mdac = 2; mdac <= div; mdac++) {           // small MDAC keeps NDAC large (p.48)
                if (div % mdac) continue;
                for (uint32_t r = 4; r >= 1; r--) {                  // R 3 or 4, like Table 6-28
                    if (k % r || k / r > 63) continue;
                    const dac_pll_t c = { .p = 1, .r = (uint8_t)r, .j = (uint8_t)(k / r),
                                          .ndac = (uint8_t)(div / mdac), .mdac = (uint8_t)mdac,
                                          .dosr = (uint16_t)dosr };
                    if (dac_pll_check(fs, &c)) {
                        *out = c;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

uint32_t dac_rate_for(uint32_t rate) { return rate < 11025 ? rate * 2 : rate; }
