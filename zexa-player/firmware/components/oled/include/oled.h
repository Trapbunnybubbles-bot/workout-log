// SSD1306 128x32 over I2C. The player works without it: every call copes with a
// missing module, and init is tried again now and then.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum { OLED_OFF, OLED_DIM, OLED_BRIGHT } oled_level_t;

esp_err_t oled_init(void);
bool oled_ready(void);
void oled_level(oled_level_t level);
void oled_show(const uint8_t *fb);      // 512 bytes; sends nothing if unchanged
