// Zexa MP3 player, rev B. The main task: buttons, screen, power, and who owns
// the card and the sound output. The player task does the files and the audio.
#include "battery.h"
#include "board.h"
#include "board_pins.h"
#include "btaudio.h"
#include "buttons.h"
#include "dac.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "handover.h"
#include "oled.h"
#include "player.h"
#include "settings.h"
#include "ui.h"
#include "update.h"
#include "volume.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "zexa";

#define TICK_MS          10
#define DRAW_MS          60
#define SPLASH_MS        1500
#define DIM_MS           15000
#define DARK_MS          60000
#define SLEEP_MS         (5 * 60 * 1000)
#define TOAST_MS         2000
#define SETTINGS_MS      3000
#define BATTERY_MS       2000
#define CARD_DET_MS      300
#define CARD_RETRIES     3
#define UPDATE_MIN_MV    3700
#define SELF_TEST_MS     60000

static uint32_t now;                    // board_ms() at the start of this pass
static buttons_t s_btn;
static handover_t s_ho;
static ho_out_t s_out;
static battery_t s_batt;
static settings_t s_set;
static bool s_set_due;
static uint32_t s_set_from;
static player_status_t s_st;

static bool s_output_up;                // a sound output has been chosen
static enum { BT_NO, BT_RECONNECT, BT_PAIR } s_bt_want;     // start once the player has let go of the DAC
static bool s_off;                      // on the way to deep sleep
static uint32_t s_last_input, s_last_active;
static bool s_hint;

static char s_toast[24], s_toast_sub[24];
static uint32_t s_toast_from;
static bool s_toast_on;

static bool s_self_test, s_dac_ok;
static int s_card_tries;
static bool s_cycling;

static void toast(const char *title, const char *sub)
{
    strlcpy(s_toast, title, sizeof(s_toast));
    strlcpy(s_toast_sub, sub ? sub : "", sizeof(s_toast_sub));
    s_toast_from = s_last_input = now;  // also lights the display
    s_toast_on = true;
    ESP_LOGI(TAG, "%s %s", s_toast, s_toast_sub);
}

static void settings_due(void)
{
    s_set_due = true;
    s_set_from = now;
}

// ------------------------------------------------ sound output

static bool on_bluetooth(void) { return s_bt_want != BT_NO || bt_state() != BT_STATE_OFF; }

static void use_bluetooth(bool pair)
{
    player_set_sink(SINK_BT_WAIT);
    s_bt_want = pair ? BT_PAIR : BT_RECONNECT;
}

static void use_jack(void)
{
    s_bt_want = BT_NO;
    player_set_sink(SINK_NONE);
    bt_stop();                          // gives its memory back before the jack needs it
    player_set_sink(SINK_JACK);
}

static void bluetooth_step(void)
{
    if (s_bt_want != BT_NO && player_idle()) {
        const bool pair = s_bt_want == BT_PAIR;
        s_bt_want = BT_NO;
        bt_set_volume(vol_to_avrcp(s_set.vol_bt));
        const esp_err_t e = bt_start(s_set.bt_known ? s_set.bt_addr : NULL, pair);
        ESP_LOGI(TAG, "Bluetooth start: %s, heap free %u, lowest %u", esp_err_to_name(e),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
        if (e != ESP_OK) {
            toast("No Bluetooth", "start failed");
            use_jack();
        }
    }
    bt_event_t ev;
    while (bt_poll(board_ms(), &ev)) {
        switch (ev.type) {
        case BT_EV_CONNECTED:
            memcpy(s_set.bt_addr, ev.addr, sizeof(s_set.bt_addr));
            s_set.bt_known = s_set.bt_on = true;
            settings_due();
            player_set_sink(SINK_BT);
            toast("Connected", NULL);
            ESP_LOGI(TAG, "heap with Bluetooth connected: %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
            break;
        case BT_EV_LOST:
            player_play(false);
            player_set_sink(SINK_BT_WAIT);
            toast("Headset lost", "reconnecting");
            break;
        case BT_EV_FAILED:              // bt_on stays as it was: try again at the next start
            toast("No headset", "using the jack");
            use_jack();
            break;
        case BT_EV_PLAY:                // some headsets only ever send PLAY
            player_play_pause();
            s_last_active = now;
            break;
        case BT_EV_PAUSE: player_play(false); break;
        case BT_EV_NEXT:  player_next(); s_last_active = now; break;
        case BT_EV_PREV:  player_prev(); s_last_active = now; break;
        case BT_EV_VOLUME:
            s_set.vol_bt = (uint8_t)vol_from_avrcp(ev.value);
            player_set_volume(s_set.vol_jack, s_set.vol_bt);
            settings_due();
            break;
        }
    }
}

static void change_volume(int by)
{
    uint8_t *v = on_bluetooth() ? &s_set.vol_bt : &s_set.vol_jack;
    const int n = vol_clamp(*v + by);
    if (n == *v) return;
    *v = (uint8_t)n;
    player_set_volume(s_set.vol_jack, s_set.vol_bt);
    if (on_bluetooth()) bt_set_volume(vol_to_avrcp(n));
    settings_due();
}

// ------------------------------------------------ card and USB

static bool update_allowed(void) { return !s_batt.valid || s_batt.mv >= UPDATE_MIN_MV; }

static void ownership_step(void)
{
    const ho_state_t before = s_ho.state;
    const ho_out_t o = ho_step(&s_ho, now, board_usb_present(), player_card_detached());

    // Let go first, then switch power, then hand over.
    if (!o.reader_run && s_out.reader_run) board_reader_run(false);
    if (!o.player_card && s_out.player_card) player_card(false, false);
    if (o.sd_power != s_out.sd_power) board_card_power(o.sd_power);
    if (o.reader_run && !s_out.reader_run) board_reader_run(true);
    if (o.player_card && !s_out.player_card) {
        player_card(true, update_allowed());
        if (!s_output_up) {             // after the card: the DAC's silent power-up takes 2 s
            s_output_up = true;
            if (s_set.bt_on) use_bluetooth(false);
            else player_set_sink(SINK_JACK);
        }
    }
    s_out = o;

    if (s_ho.state != before) {
        ESP_LOGI(TAG, "card owner state %d -> %d", before, s_ho.state);
        if (s_ho.state != HO_PLAYER) s_cycling = false;
        if (s_ho.state == HO_USB) {     // radio and DAC off: USB current goes to charging and the reader
            s_last_input = now;
            s_output_up = false;
            s_bt_want = BT_NO;
            player_set_sink(SINK_NONE);
            bt_stop();
        }
    }
    // A hung player trips the watchdog; this covers one that runs but never lets go.
    if (ho_stuck(&s_ho, now) && s_st.update_percent < 0 && s_st.card != CARD_LOADING) {
        ESP_LOGE(TAG, "player did not release the card");
        esp_restart();
    }
}

static void retry_card(void)
{
    if (s_cycling || s_ho.state != HO_PLAYER) return;
    s_cycling = true;
    ho_power_cycle(&s_ho);
}

static void card_step(void)
{
    // SD_DET is pulled up to +3V3SD, so it means nothing unless that is on.
    static int stable = -1, raw;
    static uint32_t since;
    if (s_ho.state != HO_PLAYER) {
        stable = -1;
        since = now;
        return;
    }
    const int d = gpio_get_level(PIN_SD_DET);
    if (d != raw) {
        raw = d;
        since = now;
    } else if (now - since >= CARD_DET_MS && d != stable) {
        if (stable >= 0) {              // put in or pulled out: start over either way
            s_card_tries = 0;
            retry_card();
        }
        stable = d;
    }
    if (s_st.card_error && !s_cycling) {
        if (s_card_tries++ < CARD_RETRIES) retry_card();
        else if (s_card_tries == CARD_RETRIES + 1) toast("Card error", "put it in again");
    }
}

// ------------------------------------------------ power

static void switch_off(const char *why)
{
    if (s_off || s_st.update_percent >= 0) return;
    toast(why, NULL);
    s_off = true;
    ho_sleep(&s_ho);                    // the player saves its place while letting go of the card
}

static void finish_off(void)
{
    if (!s_off || s_ho.state != HO_SLEEP || !player_idle()) return;
    if (s_output_up) {
        s_output_up = false;
        s_bt_want = BT_NO;
        player_set_sink(SINK_NONE);     // ramps the headphone driver down, then DAC reset
        bt_stop();
        return;                         // come back once the player has done it
    }
    if (settings_save(&s_set) != ESP_OK) ESP_LOGW(TAG, "settings not saved");
    oled_level(OLED_OFF);
    ESP_LOGI(TAG, "deep sleep");
    board_deep_sleep();
}

static void battery_step(void)
{
    static uint32_t last;
    static bool warned;
    if (s_batt.valid && now - last < BATTERY_MS) return;
    last = now;
    const int mv = board_battery_mv();
    if (mv < 0) return;
    const batt_level_t l = batt_update(&s_batt, now, mv, board_usb_present());
    if (l == BATT_LOW && !warned) toast("Battery low", "please charge");
    warned = l == BATT_LOW || l == BATT_EMPTY;
    if (l == BATT_EMPTY) switch_off("Battery empty");
}

// ------------------------------------------------ after an update

static void self_test_step(void)
{
    if (!s_self_test) return;
    const bool usb = s_ho.state == HO_USB;
    const bool settled = usb || (s_ho.state == HO_PLAYER && player_idle() && s_st.card != CARD_LOADING);
    if (!settled) {
        if (now > SELF_TEST_MS) update_reject();
        return;
    }
    // The DAC must answer, and a card that is in the slot must be readable: without
    // that the next update could not be installed from a card either.
    const bool card_ok = usb || s_st.card == CARD_READY || gpio_get_level(PIN_SD_DET) == 1;
    if (!s_dac_ok || !card_ok || s_st.dac_fault) update_reject();
    s_self_test = false;
    update_accept();
    toast("Updated", esp_app_get_description()->version);
}

// ------------------------------------------------ buttons and screen

static void buttons_step(void)
{
    btn_event_t ev[BTN_COUNT];
    const uint8_t down = board_buttons();
    const int n = btn_step(&s_btn, now, down, ev);
    if (!(down & BTN_MASK(BTN_PLAY))) s_hint = false;
    if (down) s_last_input = now;
    for (int i = 0; i < n && !s_off; i++) {
        s_last_active = now;
        s_toast_on = false;
        switch (ev[i]) {
        case BTN_EV_PLAY_SHORT:
            if (s_st.card == CARD_READY) {
                player_play_pause();
            } else {
                s_card_tries = 0;
                retry_card();
            }
            break;
        case BTN_EV_PLAY_HINT: s_hint = true; break;
        case BTN_EV_PLAY_LONG:
            if (s_ho.state != HO_PLAYER) break;
            if (on_bluetooth()) {
                s_set.bt_on = false;
                settings_due();
                toast("Headphone jack", NULL);
                use_jack();
            } else {
                use_bluetooth(true);
            }
            break;
        case BTN_EV_PLAY_OFF:
            if (board_usb_present()) toast("On USB", "unplug first");
            else switch_off("Switching off");
            break;
        case BTN_EV_NEXT:     player_next(); break;
        case BTN_EV_PREV:     player_prev(); break;
        case BTN_EV_VOL_UP:   change_volume(1); break;
        case BTN_EV_VOL_DOWN: change_volume(-1); break;
        case BTN_EV_NONE:     break;
        }
    }
}

static void screen_step(void)
{
    static uint32_t drawn, anim_from, title_id, retry;
    static uint8_t fb[UI_FB_SIZE];
    static char line[24];

    if (s_toast_on && now - s_toast_from >= TOAST_MS && !s_off) s_toast_on = false;
    const uint32_t idle = now - s_last_input;
    oled_level(idle < DIM_MS || s_st.update_percent >= 0 ? OLED_BRIGHT : idle < DARK_MS ? OLED_DIM : OLED_OFF);
    if (now - drawn < DRAW_MS || (idle >= DARK_MS && s_st.update_percent < 0)) return;
    drawn = now;
    if (now - retry >= 5000) {          // brings a display back after a bus fault; cheap if it is fine
        retry = now;
        if (!oled_ready()) oled_init();
    }
    if (title_id != s_st.title_id) {
        title_id = s_st.title_id;
        anim_from = now;
    }

    const bt_state_t bt = bt_state();
    ui_model_t m = {
        .screen = UI_MESSAGE, .sub = "", .playing = s_st.playing,
        .elapsed_ms = s_st.elapsed_ms, .total_ms = s_st.total_ms, .track = s_st.track + 1, .tracks = s_st.tracks,
        .volume = on_bluetooth() ? s_set.vol_bt : s_set.vol_jack,
        .battery = s_batt.valid ? batt_percent(s_batt.mv) : -1, .battery_low = s_batt.level != BATT_OK,
        .bt = bt == BT_STATE_CONNECTED ? UI_BT_ON : on_bluetooth() ? UI_BT_BUSY : UI_BT_OFF,
        .anim_ms = now - anim_from,
    };
    if (now < SPLASH_MS) {
        m.screen = UI_SPLASH;
    } else if (s_st.update_percent >= 0) {
        snprintf(line, sizeof(line), "Updating %d%%", s_st.update_percent);
        m.title = line;
        m.sub = "do not unplug";
    } else if (s_hint) {
        m.title = on_bluetooth() ? "Jack" : "Bluetooth";
        m.sub = "keep holding:off";
    } else if (s_toast_on) {
        m.title = s_toast;
        m.sub = s_toast_sub;
    } else if (s_ho.usb) {
        m.screen = UI_USB;
    } else if (bt == BT_STATE_SCANNING || s_bt_want == BT_PAIR) {
        m.title = "Pairing";
        m.sub = "looking...";
    } else if (s_ho.state != HO_PLAYER || s_st.card == CARD_LOADING) {
        m.title = "Reading card";
    } else if (s_st.card == CARD_UNREADABLE) {
        m.title = "Unknown card";
        m.sub = "format as FAT32";
    } else if (s_st.card == CARD_ABSENT) {
        m.title = "No card";
    } else if (s_st.tracks == 0) {
        m.title = "No MP3 files";
    } else if (s_st.nothing_playable) {
        m.title = "Cannot play";
        m.sub = "no good files";
    } else if (s_st.dac_fault) {
        m.title = "Sound fault";
        m.sub = "PLAY: try again";
    } else {
        m.screen = UI_PLAYER;
        m.title = s_st.title;
    }
    ui_draw(fb, &m);
    oled_show(fb);
}

static void notices_step(void)
{
    static bool rejected, need_power, full;
    if (s_st.update_rejected && !rejected) toast("Update refused", "bad zexa.bin");
    if (s_st.update_needs_battery && !need_power) toast("Update waits", "charge first");
    if (s_st.list_full && !full) toast("List is full", "some left out");
    rejected = s_st.update_rejected;
    need_power = s_st.update_needs_battery;
    full = s_st.list_full;
    if (s_st.update_ready) {
        ESP_LOGI(TAG, "restarting into the new image");
        board_safe_state();
        esp_restart();
    }
}

void app_main(void)
{
    board_safe_state();
    ESP_LOGI(TAG, "Zexa %s, reset reason %d", esp_app_get_description()->version, esp_reset_reason());

    // A new image that cannot even do this goes back to the old one.
    s_self_test = update_pending_check();
    const esp_err_t board_err = board_init();
    const esp_err_t nvs_err = settings_init();
    if (board_err != ESP_OK || nvs_err != ESP_OK) {
        ESP_LOGE(TAG, "board %s, settings %s", esp_err_to_name(board_err), esp_err_to_name(nvs_err));
        if (s_self_test) update_reject();
        vTaskDelay(pdMS_TO_TICKS(2000));
        esp_restart();
    }
    s_set = settings_load();
    if (oled_init() != ESP_OK) ESP_LOGW(TAG, "no display: carrying on without it");
    oled_show(splash_bits);
    s_dac_ok = dac_probe() == ESP_OK;

    now = s_last_input = s_last_active = board_ms();
    btn_init(&s_btn, now, board_buttons());
    batt_init(&s_batt);
    ho_init(&s_ho, now, board_usb_present());
    battery_step();
    if (s_batt.valid && s_batt.mv < BATT_EMPTY_MV && !board_usb_present()) {
        ESP_LOGW(TAG, "battery empty: %d mV", s_batt.mv);
        static uint8_t fb[UI_FB_SIZE];
        ui_draw(fb, &(ui_model_t){ .screen = UI_MESSAGE, .title = "Battery empty", .sub = "please charge", .battery = 0 });
        oled_show(fb);
        vTaskDelay(pdMS_TO_TICKS(2000));
        oled_level(OLED_OFF);
        board_deep_sleep();
    }
    ESP_ERROR_CHECK(player_start(s_set.vol_jack, s_set.vol_bt));
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    ESP_LOGI(TAG, "battery %d mV, heap free %u, largest block %u", s_batt.mv,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    for (TickType_t t = xTaskGetTickCount();;) {
        now = board_ms();
        s_st = player_status();
        ownership_step();
        buttons_step();
        bluetooth_step();
        card_step();
        battery_step();
        self_test_step();
        notices_step();
        if (s_st.playing || s_ho.usb || s_st.update_percent >= 0 || bt_state() == BT_STATE_SCANNING) s_last_active = now;
        if (now - s_last_active >= SLEEP_MS) switch_off("Sleeping");
        if (s_set_due && now - s_set_from >= SETTINGS_MS) {
            s_set_due = false;
            if (settings_save(&s_set) != ESP_OK) ESP_LOGW(TAG, "settings not saved");
        }
        screen_step();
        finish_off();
        esp_task_wdt_reset();
        if (xTaskDelayUntil(&t, pdMS_TO_TICKS(TICK_MS)) == pdFALSE) t = xTaskGetTickCount();   // late: do not try to catch up
    }
}
