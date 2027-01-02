#include "oled.h"
#include "board.h"
#include "board_pins.h"
#include "esp_check.h"
#include "esp_log.h"
#include "ui.h"
#include <string.h>

// ASSUMED part: the 0.91 in module is not fixed yet, and the project has no SSD1306
// datasheet. Command codes match ESP-IDF's own driver (esp_lcd_panel_ssd1306.c);
// contrast (0x81), pre-charge (0xD9) and VCOMH (0xDB) are left at or near reset values.
static const char *TAG = "oled";
static i2c_master_dev_handle_t s_dev;
static bool s_ready, s_dirty = true;
static uint8_t s_shown[UI_FB_SIZE];
static oled_level_t s_level = OLED_BRIGHT;

#define TIMEOUT_MS 50

static esp_err_t cmds(const uint8_t *c, size_t n)
{
    uint8_t b[24] = { 0x00 };          // control byte: commands follow
    if (n >= sizeof(b)) return ESP_ERR_INVALID_SIZE;
    memcpy(b + 1, c, n);
    return i2c_master_transmit(s_dev, b, n + 1, TIMEOUT_MS);
}

static void failed(esp_err_t e)
{
    if (s_ready) ESP_LOGW(TAG, "display lost: %s", esp_err_to_name(e));
    s_ready = false;
}

static esp_err_t apply_level(void)
{
    const uint8_t c[] = { 0x81, s_level == OLED_BRIGHT ? 0x8f : 0x01, s_level == OLED_OFF ? 0xae : 0xaf };
    return cmds(c, sizeof(c));
}

esp_err_t oled_init(void)
{
    if (!s_dev) {
        const i2c_device_config_t d = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = I2C_ADDR_OLED, .scl_speed_hz = 400000 };
        ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(board_i2c(), &d, &s_dev), TAG, "add device");
    }
    static const uint8_t init[] = {
        0xae,                          // display off while it is set up
        0xa8, UI_H - 1,                // multiplex: 32 rows
        0xda, 0x02,                    // COM pins for a 32-row panel
        0x20, 0x00,                    // horizontal addressing
        0x8d, 0x14,                    // charge pump on: the module has only 3.3 V
#if OLED_ROTATE_180
        0xa0, 0xc0,
#else
        0xa1, 0xc8,
#endif
        0xa6,                          // not inverted
    };
    ESP_RETURN_ON_ERROR(cmds(init, sizeof(init)), TAG, "no display");
    s_ready = s_dirty = true;
    return ESP_OK;
}

bool oled_ready(void) { return s_ready; }

void oled_level(oled_level_t level)
{
    if (level == s_level) return;
    s_level = level;
    if (!s_ready || s_dirty) return;   // oled_show() applies it after the first picture
    const esp_err_t e = apply_level();
    if (e != ESP_OK) failed(e);
}

void oled_show(const uint8_t *fb)
{
    if (!s_ready || (!s_dirty && memcmp(fb, s_shown, UI_FB_SIZE) == 0)) return;
    static uint8_t b[1 + UI_FB_SIZE];
    static const uint8_t window[] = { 0x21, 0, UI_W - 1, 0x22, 0, UI_H / 8 - 1 };
    b[0] = 0x40;                       // control byte: data follows
    memcpy(b + 1, fb, UI_FB_SIZE);
    esp_err_t e = cmds(window, sizeof(window));
    if (e == ESP_OK) e = i2c_master_transmit(s_dev, b, sizeof(b), TIMEOUT_MS);
    if (e == ESP_OK && s_dirty) e = apply_level();     // on only once its memory holds a picture
    if (e != ESP_OK) {
        failed(e);
        return;
    }
    s_dirty = false;
    memcpy(s_shown, fb, UI_FB_SIZE);
}
