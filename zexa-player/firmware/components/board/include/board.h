// Board-level hardware: safe pin states, card supply, buttons, battery, I2C bus.
#pragma once
#include "driver/i2c_master.h"
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

void board_safe_state(void);       // first thing at boot, last thing before sleep
esp_err_t board_init(void);        // buttons, ADC, I2C
uint32_t board_ms(void);           // wraps after 49 days: compare by subtraction

uint8_t board_buttons(void);       // BTN_MASK() bits of the pressed buttons
bool board_usb_present(void);      // raw USB_DET
int board_battery_mv(void);        // < 0 on error

// Order matters in these two; see handover.h for the rules.
void board_card_power(bool on);
void board_reader_run(bool run);
void board_float_card_pins(void);

i2c_master_bus_handle_t board_i2c(void);

// Does not return. Wakes on PLAY or on USB being plugged in.
void board_deep_sleep(void) __attribute__((noreturn));
