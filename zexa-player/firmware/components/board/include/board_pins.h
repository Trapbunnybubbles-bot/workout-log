// Zexa rev B pin map. Source: hw/kicad/circuit.py, dict N (module pads of U5);
// pad to GPIO from the ESP32-MINI-1 datasheet v1.8, Table 3 (PDF p. 11-12).
// This is the only place that names a GPIO.
#pragma once
#include "driver/gpio.h"
#include "hal/adc_types.h"

//                                         pad  net          notes
#define PIN_BTN_PLAY    GPIO_NUM_0      // 21   BTN_PLAY     boot strap, 10k pull-up R7, RTC wake
#define PIN_BTN_PREV    GPIO_NUM_32     // 11   BTN_PREV     internal pull-up
#define PIN_BTN_VOLDN   GPIO_NUM_5      // 29   BTN_VOLDN    strap (SDIO timing only), internal pull-up
#define PIN_BTN_NEXT    GPIO_NUM_4      // 22   BTN_NEXT     internal pull-up; SD slot 1 D1, unused in 1-bit mode
#define PIN_BTN_VOLUP   GPIO_NUM_18     // 30   BTN_VOLUP    internal pull-up
#define PIN_USB_DET     GPIO_NUM_34     // 9    USB_DET      input only, VBUS x 150k/250k, RTC wake
#define PIN_VBAT_SENSE  GPIO_NUM_35     // 10   VBAT_SENSE   input only, VBAT / 2
#define VBAT_ADC_UNIT   ADC_UNIT_1
#define VBAT_ADC_CHAN   ADC_CHANNEL_7
#define VBAT_DIVIDER    2               //      470k / 470k (R8, R9)
#define PIN_SD_DET      GPIO_NUM_39     // 7    SD_DET       input only, pulled up to +3V3SD: valid only with it on
#define PIN_I2C_SDA     GPIO_NUM_21     // 34   I2C_SDA      4.7k pull-up
#define PIN_I2C_SCL     GPIO_NUM_22     // 33   I2C_SCL      4.7k pull-up
#define PIN_SD_CLK      GPIO_NUM_14     // 16   SD_CLK_R     SDMMC slot 1 (fixed IOMUX pins)
#define PIN_SD_CMD      GPIO_NUM_15     // 19   SD_CMD       strap: low silences the ROM boot log
#define PIN_SD_D0       GPIO_NUM_2      // 20   SD_D0        strap: must be low for serial download
#define PIN_SD_PWR      GPIO_NUM_19     // 32   SD_PWR       enables U7 (+3V3SD); 100k pull-down
#define PIN_RD_NRST     GPIO_NUM_23     // 31   RD_nRST      USB2244 reset, active low; 100k pull-down
#define PIN_I2S_BCLK    GPIO_NUM_26     // 14   I2S_BCLK
#define PIN_I2S_WCLK    GPIO_NUM_25     // 13   I2S_WCLK
#define PIN_I2S_DIN     GPIO_NUM_27     // 15   I2S_DIN      data into the DAC
#define PIN_DAC_NRST    GPIO_NUM_33     // 12   DAC_nRST     active low; 100k pull-down

#define I2C_ADDR_DAC    0x18
#define I2C_ADDR_OLED   0x3C

// Set to 1 if the picture is upside down: depends on how the module is mounted.
#define OLED_ROTATE_180 0
