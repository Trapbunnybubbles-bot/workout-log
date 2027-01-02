// Every "p. N" is the PDF page of TI SLAS671C (hw/datasheets/tlv320dac3100.pdf).
#include "dac.h"
#include "board.h"
#include "board_pins.h"
#include "dac_pll.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "volume.h"

static const char *TAG = "dac";

// Page 0
#define R_CLKMUX   0x04
#define R_PLL_PR   0x05
#define R_PLL_J    0x06
#define R_PLL_DH   0x07
#define R_PLL_DL   0x08
#define R_NDAC     0x0b
#define R_MDAC     0x0c
#define R_DOSRH    0x0d
#define R_DOSRL    0x0e
#define R_IFACE    0x1b
#define R_FLAGS    0x25
#define R_PRB      0x3c
#define R_DACPATH  0x3f
#define R_MUTE     0x40
#define R_VOL_L    0x41
#define R_VOL_R    0x42
#define R_VOLPIN   0x74
// Page 1
#define R1_HPDRV   0x1f
#define R1_POP     0x21
#define R1_ROUTE   0x23
#define R1_HPL_AVOL 0x24
#define R1_HPR_AVOL 0x25
#define R1_HPL_PGA 0x28
#define R1_HPR_PGA 0x29
#define R1_PWRDOWN 0x2e

#define FLAG_DACS  0x88                    // left and right DAC powered (p. 70)
#define FLAG_HPS   0x22                    // HPL and HPR drivers powered

#define DMA_BUFS   8
#define DMA_FRAMES 480                     // 8 x 480 frames = 87 ms at 44.1 kHz

static i2c_master_dev_handle_t s_dev;
static i2s_chan_handle_t s_i2s;
static bool s_open;
static int s_page = -1;
static uint32_t s_rate;

static esp_err_t wr(int page, uint8_t reg, uint8_t val)
{
    if (page != s_page) {
        const uint8_t sel[] = { 0, (uint8_t)page };
        s_page = -1;
        ESP_RETURN_ON_ERROR(i2c_master_transmit(s_dev, sel, 2, 50), TAG, "page %d", page);
        s_page = page;
    }
    const uint8_t b[] = { reg, val };
    return i2c_master_transmit(s_dev, b, 2, 50);
}

static esp_err_t rd0(uint8_t reg, uint8_t *val)
{
    if (s_page != 0) {
        const uint8_t sel[] = { 0, 0 };
        ESP_RETURN_ON_ERROR(i2c_master_transmit(s_dev, sel, 2, 50), TAG, "page 0");
        s_page = 0;
    }
    return i2c_master_transmit_receive(s_dev, &reg, 1, val, 1, 50);
}

// Wait until (flags & mask) == want.
static esp_err_t wait_flags(uint8_t mask, uint8_t want, int timeout_ms)
{
    for (int t = 0;; t += 10) {
        uint8_t f;
        ESP_RETURN_ON_ERROR(rd0(R_FLAGS, &f), TAG, "flags");
        if ((f & mask) == want) return ESP_OK;
        if (t >= timeout_ms) return ESP_ERR_TIMEOUT;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static esp_err_t hw_reset(void)
{
    if (!s_dev) {
        const i2c_device_config_t d = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = I2C_ADDR_DAC, .scl_speed_hz = 400000 };
        ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(board_i2c(), &d, &s_dev), TAG, "add device");
    }
    // RESET low for at least 10 ns; then no register use for 1 ms (p. 20).
    gpio_set_level(PIN_DAC_NRST, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
    gpio_set_level(PIN_DAC_NRST, 1);
    vTaskDelay(pdMS_TO_TICKS(5));
    s_page = -1;
    uint8_t v;
    ESP_RETURN_ON_ERROR(rd0(R_PLL_PR, &v), TAG, "DAC does not answer");
    // Reset value: PLL off, P = 1, R = 1 (Table 6-36, p. 66).
    ESP_RETURN_ON_FALSE(v == 0x11, ESP_ERR_INVALID_RESPONSE, TAG, "unexpected register value 0x%02x", v);
    return ESP_OK;
}

esp_err_t dac_probe(void)
{
    const esp_err_t e = hw_reset();
    gpio_set_level(PIN_DAC_NRST, 0);
    return e;
}

static i2s_std_clk_config_t clock_for(uint32_t rate)
{
    i2s_std_clk_config_t c = I2S_STD_CLK_DEFAULT_CONFIG(rate);
    c.clk_src = I2S_CLK_SRC_APLL;          // exact 44.1 kHz family and a steady BCLK for the DAC's PLL
    return c;
}

static esp_err_t i2s_start(uint32_t rate)
{
    i2s_chan_config_t ch = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ch.dma_desc_num = DMA_BUFS;
    ch.dma_frame_num = DMA_FRAMES;
    ch.auto_clear_after_cb = true;         // an underrun plays silence instead of the last buffer again
    ESP_RETURN_ON_ERROR(i2s_new_channel(&ch, &s_i2s, NULL), TAG, "i2s channel");
    const i2s_std_config_t c = {
        .clk_cfg = clock_for(rate),
        // 32-bit slots: BCLK = 64 x rate, the PLL input that dac_pll.c assumes.
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = PIN_I2S_BCLK, .ws = PIN_I2S_WCLK, .dout = PIN_I2S_DIN, .din = I2S_GPIO_UNUSED },
    };
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_i2s, &c), TAG, "i2s mode");
    return i2s_channel_enable(s_i2s);
}

static void i2s_stop(void)
{
    if (!s_i2s) return;
    i2s_channel_disable(s_i2s);            // fails harmlessly if it never started
    i2s_del_channel(s_i2s);
    s_i2s = NULL;
}

// BCLK must be running already.
static esp_err_t start_clocks(uint32_t rate)
{
    dac_pll_t p;
    ESP_RETURN_ON_FALSE(dac_pll_solve(rate, &p), ESP_ERR_NOT_SUPPORTED, TAG, "no PLL setting for %lu Hz", (unsigned long)rate);
    ESP_RETURN_ON_ERROR(wr(0, R_CLKMUX, 0x07), TAG, "clk");     // PLL from BCLK, CODEC_CLKIN from PLL (p. 66)
    ESP_RETURN_ON_ERROR(wr(0, R_PLL_J, p.j), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_PLL_DH, 0), TAG, "clk");        // D = 0, MSB then LSB (p. 55)
    ESP_RETURN_ON_ERROR(wr(0, R_PLL_DL, 0), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_PLL_PR, 0x80 | (p.p & 7) << 4 | (p.r & 15)), TAG, "clk");
    vTaskDelay(pdMS_TO_TICKS(20));                              // PLL start-up, about 10 ms (p. 20)
    ESP_RETURN_ON_ERROR(wr(0, R_NDAC, 0x80 | p.ndac), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_MDAC, 0x80 | p.mdac), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_DOSRH, p.dosr >> 8), TAG, "clk");   // MSB then LSB (p. 67)
    return wr(0, R_DOSRL, p.dosr & 0xff);
}

static esp_err_t power_up(uint32_t rate, int volume)
{
    ESP_RETURN_ON_ERROR(hw_reset(), TAG, "reset");
    ESP_RETURN_ON_ERROR(i2s_start(rate), TAG, "i2s");
    // Order of the steps: p. 48-49.
    ESP_RETURN_ON_ERROR(start_clocks(rate), TAG, "clocks");
    ESP_RETURN_ON_ERROR(wr(0, R_IFACE, 0x30), TAG, "iface");    // I2S, 32 bits, BCLK and WCLK inputs (p. 68)
    ESP_RETURN_ON_ERROR(wr(0, R_PRB, 1), TAG, "prb");           // PRB_P1: stereo, filter A (p. 25)
    ESP_RETURN_ON_ERROR(wr(0, R_VOLPIN, 0), TAG, "volpin");     // the volume pin is not used (p. 50)

    // Headphone drivers (p. 81-84). The output capacitors are 220 uF, so use TI's slow
    // ramp from the example on p. 50: 1.22 s power-on, 3.9 ms steps; D7 = 1 powers the DAC
    // down only after the drivers.
    ESP_RETURN_ON_ERROR(wr(1, R1_HPDRV, 0x14), TAG, "hp");      // common mode 1.65 V, current limit, still off
    ESP_RETURN_ON_ERROR(wr(1, R1_POP, 0xce), TAG, "hp");
    ESP_RETURN_ON_ERROR(wr(1, R1_ROUTE, 0x44), TAG, "hp");      // each DAC through its own mixer
    // Analogue volume: routed (D7), -0.5 dB per step (Table 6-24, p. 45). This is the loudness cap.
    ESP_RETURN_ON_ERROR(wr(1, R1_HPL_AVOL, 0x80 | DAC_CAP_DB * 2), TAG, "hp");
    ESP_RETURN_ON_ERROR(wr(1, R1_HPR_AVOL, 0x80 | DAC_CAP_DB * 2), TAG, "hp");
    ESP_RETURN_ON_ERROR(wr(1, R1_HPL_PGA, 0x06), TAG, "hp");    // 0 dB, not muted
    ESP_RETURN_ON_ERROR(wr(1, R1_HPR_PGA, 0x06), TAG, "hp");
    ESP_RETURN_ON_ERROR(wr(1, R1_HPDRV, 0xd4), TAG, "hp");      // both drivers on
    ESP_RETURN_ON_ERROR(wait_flags(FLAG_HPS, FLAG_HPS, 4000), TAG, "headphone drivers");

    ESP_RETURN_ON_ERROR(wr(0, R_MUTE, 0x0c), TAG, "mute");
    ESP_RETURN_ON_ERROR(dac_set_volume(volume), TAG, "volume");
    return wr(0, R_DACPATH, 0xd4);         // DACs on, left to left, right to right, soft-stepping (p. 75)
}

esp_err_t dac_open(uint32_t rate, int volume)
{
    if (s_open) return dac_set_rate(rate);
    const esp_err_t e = power_up(rate, volume);
    if (e != ESP_OK) {
        gpio_set_level(PIN_DAC_NRST, 0);
        i2s_stop();
        return e;
    }
    s_open = true;
    s_rate = rate;
    return ESP_OK;
}

void dac_close(void)
{
    if (s_open) {
        dac_mute(true);
        // Software power-down in the order set by R1_POP D7 (p. 82, 85).
        if (wr(1, R1_PWRDOWN, 0x80) != ESP_OK || wait_flags(FLAG_DACS | FLAG_HPS, 0, 2000) != ESP_OK)
            ESP_LOGW(TAG, "power-down not confirmed");
    }
    gpio_set_level(PIN_DAC_NRST, 0);
    i2s_stop();
    s_open = false;
}

bool dac_is_open(void) { return s_open; }

esp_err_t dac_set_rate(uint32_t rate)
{
    if (!s_open) return ESP_ERR_INVALID_STATE;
    if (rate == s_rate) return ESP_OK;
    vTaskDelay(pdMS_TO_TICKS(DMA_BUFS * DMA_FRAMES * 1000 / s_rate + 10));   // let the tail play out
    ESP_RETURN_ON_ERROR(dac_mute(true), TAG, "mute");
    // DACs first, and dividers only when the flags say they are down; PLL last (p. 53, 55).
    // The headphone drivers stay on, so there is no pop.
    ESP_RETURN_ON_ERROR(wr(0, R_DACPATH, 0x14), TAG, "dac off");
    ESP_RETURN_ON_ERROR(wait_flags(FLAG_DACS, 0, 200), TAG, "dac off");
    ESP_RETURN_ON_ERROR(wr(0, R_MDAC, 0x01), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_NDAC, 0x01), TAG, "clk");
    ESP_RETURN_ON_ERROR(wr(0, R_PLL_PR, 0x11), TAG, "clk");
    s_rate = 0;                            // if anything below fails, the next call tries again in full
    const i2s_std_clk_config_t c = clock_for(rate);
    ESP_RETURN_ON_ERROR(i2s_channel_disable(s_i2s), TAG, "i2s");
    const esp_err_t e = i2s_channel_reconfig_std_clock(s_i2s, &c);
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_i2s), TAG, "i2s");
    ESP_RETURN_ON_ERROR(e, TAG, "i2s clock");
    ESP_RETURN_ON_ERROR(start_clocks(rate), TAG, "clocks");
    ESP_RETURN_ON_ERROR(wr(0, R_DACPATH, 0xd4), TAG, "dac on");
    s_rate = rate;
    return ESP_OK;
}

esp_err_t dac_set_volume(int volume)
{
    const int h = vol_half_db(volume);     // 0.5 dB steps below 0 dB; the code is its two's complement (p. 75)
    const uint8_t code = h < 0 ? 0x81 : (uint8_t)-h;   // step 0: -63.5 dB, below the -10 dB cap
    ESP_RETURN_ON_ERROR(wr(0, R_VOL_L, code), TAG, "volume");
    return wr(0, R_VOL_R, code);
}

esp_err_t dac_mute(bool mute)
{
    ESP_RETURN_ON_ERROR(wr(0, R_MUTE, mute ? 0x0c : 0x00), TAG, "mute");
    if (mute) vTaskDelay(pdMS_TO_TICKS(30));   // soft-step down: 20 ms at 48 kHz, 25 ms at 32 kHz (p. 43)
    return ESP_OK;
}

int dac_write(const int16_t *pcm, size_t frames, uint32_t timeout_ms)
{
    static int32_t w[2 * 128];
    size_t done = 0;
    while (done < frames) {
        size_t n = frames - done, put = 0;
        if (n > 128) n = 128;
        for (size_t i = 0; i < 2 * n; i++) w[i] = (int32_t)((uint32_t)pcm[2 * done + i] << 16);
        const esp_err_t e = i2s_channel_write(s_i2s, w, n * 8, &put, timeout_ms);
        done += put / 8;
        if (e == ESP_ERR_TIMEOUT) break;
        if (e != ESP_OK) return -1;
    }
    return (int)done;
}
