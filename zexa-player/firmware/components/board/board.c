#include "board.h"
#include "board_pins.h"
#include "buttons.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "board";
static i2c_master_bus_handle_t s_i2c;
static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;

static const gpio_num_t BTN_PIN[BTN_COUNT] = {
    [BTN_PLAY] = PIN_BTN_PLAY, [BTN_NEXT] = PIN_BTN_NEXT, [BTN_PREV] = PIN_BTN_PREV,
    [BTN_VOLUP] = PIN_BTN_VOLUP, [BTN_VOLDN] = PIN_BTN_VOLDN,
};

static void output(gpio_num_t pin, int level)
{
    gpio_set_level(pin, level);        // level first, so the pin never shows the wrong one
    const gpio_config_t c = { .pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT };
    ESP_ERROR_CHECK(gpio_config(&c));
}

static esp_err_t input(uint64_t mask, bool pull_up)
{
    const gpio_config_t c = { .pin_bit_mask = mask, .mode = GPIO_MODE_INPUT, .pull_up_en = pull_up };
    return gpio_config(&c);
}

// Not gpio_reset_pin(): that turns the internal pull-ups on, which would feed
// the card and reader through their pins while +3V3SD is off.
void board_float_card_pins(void)
{
    const gpio_config_t c = {
        .pin_bit_mask = 1ULL << PIN_SD_CLK | 1ULL << PIN_SD_CMD | 1ULL << PIN_SD_D0,
        .mode = GPIO_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&c));
}

void board_safe_state(void)
{
    output(PIN_RD_NRST, 0);            // reader in reset before anything else touches the card
    board_float_card_pins();
    output(PIN_SD_PWR, 0);
    output(PIN_DAC_NRST, 0);
}

void board_card_power(bool on) { gpio_set_level(PIN_SD_PWR, on); }
void board_reader_run(bool run) { gpio_set_level(PIN_RD_NRST, run); }
uint32_t board_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
i2c_master_bus_handle_t board_i2c(void) { return s_i2c; }
bool board_usb_present(void) { return gpio_get_level(PIN_USB_DET); }

uint8_t board_buttons(void)
{
    uint8_t m = 0;
    for (int i = 0; i < BTN_COUNT; i++)
        if (gpio_get_level(BTN_PIN[i]) == 0) m |= BTN_MASK(i);
    return m;
}

esp_err_t board_init(void)
{
    rtc_gpio_deinit(PIN_BTN_PLAY);     // may still belong to the RTC after deep sleep
    rtc_gpio_deinit(PIN_USB_DET);
    ESP_RETURN_ON_ERROR(input(1ULL << PIN_BTN_PLAY | 1ULL << PIN_USB_DET | 1ULL << PIN_SD_DET, false), TAG, "gpio");
    ESP_RETURN_ON_ERROR(input(1ULL << PIN_BTN_PREV | 1ULL << PIN_BTN_NEXT | 1ULL << PIN_BTN_VOLUP |
                              1ULL << PIN_BTN_VOLDN, true), TAG, "gpio");

    const adc_oneshot_unit_init_cfg_t unit = { .unit_id = VBAT_ADC_UNIT };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit, &s_adc), TAG, "adc");
    // VBAT / 2 reaches 2.1 V, which needs the widest input range.
    const adc_oneshot_chan_cfg_t ch = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc, VBAT_ADC_CHAN, &ch), TAG, "adc channel");
    const adc_cali_line_fitting_config_t cal = {
        .unit_id = VBAT_ADC_UNIT, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12,
        .default_vref = 1100,          // used only if the chip has no factory calibration in eFuse
    };
    ESP_RETURN_ON_ERROR(adc_cali_create_scheme_line_fitting(&cal, &s_cali), TAG, "adc calibration");

    const i2c_master_bus_config_t bus = {
        .i2c_port = I2C_NUM_0, .sda_io_num = PIN_I2C_SDA, .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
    };
    return i2c_new_master_bus(&bus, &s_i2c);
}

int board_battery_mv(void)
{
    int sum = 0;
    for (int i = 0; i < 16; i++) {
        int raw, mv;
        if (adc_oneshot_read(s_adc, VBAT_ADC_CHAN, &raw) != ESP_OK || adc_cali_raw_to_voltage(s_cali, raw, &mv) != ESP_OK)
            return -1;
        sum += mv;
    }
    return sum * VBAT_DIVIDER / 16;
}

void board_deep_sleep(void)
{
    board_safe_state();
    // PLAY wakes on low, so wait for the finger to lift. If it never does (stuck
    // button), sleep anyway and let only USB wake the board.
    const uint32_t t0 = board_ms();
    uint32_t up_since = t0;
    bool released = false;
    while (!released && board_ms() - t0 < 30000) {
        if (gpio_get_level(PIN_BTN_PLAY) == 0) up_since = board_ms();
        released = board_ms() - up_since >= 100;
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (board_usb_present()) esp_restart();   // plugged in meanwhile: start again as a USB drive
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (released) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_sleep_enable_ext0_wakeup(PIN_BTN_PLAY, 0));
    } else {
        ESP_LOGW(TAG, "PLAY is stuck down: only USB will wake the board");
    }
    // R26, R27 and R14 hold +3V3SD off and the reader and DAC in reset while the pins float.
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_sleep_enable_ext1_wakeup_io(1ULL << PIN_USB_DET, ESP_EXT1_WAKEUP_ANY_HIGH));
    esp_deep_sleep_start();
}
