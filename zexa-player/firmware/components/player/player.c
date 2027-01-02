#include "player.h"
#include "board.h"
#include "btaudio.h"
#include "card.h"
#include "dac.h"
#include "dac_pll.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mp3stream.h"
#include "playlist.h"
#include "resample.h"
#include "settings.h"
#include "update.h"
#include "volume.h"
#include <fcntl.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *TAG = "player";

// minimp3 keeps about 16 KB of working memory on the stack while it decodes.
#define STACK_BYTES  (21 * 1024)
#define MAX_TRACKS   1000
#define MAX_DIRS     200
#define ARENA_BYTES  (32 * 1024)
#define SAVE_DELAY_MS 3000
#define OUT_FRAMES   256

typedef enum { C_TOGGLE, C_PLAY, C_PAUSE, C_NEXT, C_PREV, C_SINK, C_VOLUME, C_ATTACH, C_DETACH } cmd_type_t;
typedef struct { uint8_t type, a, b; } cmd_t;

static StaticTask_t s_tcb;
static uint8_t s_q_store[16 * sizeof(cmd_t)];
static StaticQueue_t s_q_mem;
static QueueHandle_t s_q;
static StaticSemaphore_t s_lock_mem;
static SemaphoreHandle_t s_lock;
static player_status_t s_st = { .update_percent = -1 };      // under s_lock
static atomic_uint s_sent, s_done;
static atomic_bool s_detached = true;

// Everything below belongs to the player task.
static char *s_arena;
static uint16_t s_dirs[MAX_DIRS];
static pl_track_t *s_tracks;
static playlist_t s_pl;
static mp3s_t s_mp3;
static int16_t s_pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
static int16_t s_out[OUT_FRAMES * 2];
static resampler_t s_rs;
static int s_fd = -1;
static int s_cur, s_step = 1, s_bad_run;
static bool s_playing, s_opened, s_muted = true;
static uint32_t s_resume_off, s_resume_ms;
static bool s_save_due;
static uint32_t s_save_from;
static player_sink_t s_sink = SINK_NONE;
static int s_vol_jack, s_vol_bt;
static int32_t s_bt_gain;

#define STATUS(...) do { xSemaphoreTake(s_lock, portMAX_DELAY); __VA_ARGS__; xSemaphoreGive(s_lock); } while (0)

// ------------------------------------------------ files

static int file_read(void *ctx, void *buf, size_t n)
{
    (void)ctx;
    return (int)read(s_fd, buf, n);
}

static bool file_seek(void *ctx, uint32_t off)
{
    (void)ctx;
    return lseek(s_fd, (off_t)off, SEEK_SET) == (off_t)off;
}

static void close_track(void)
{
    if (s_fd >= 0) close(s_fd);
    s_fd = -1;
    s_opened = false;
}

static void save_soon(void)
{
    s_save_due = true;
    s_save_from = board_ms();
}

static void save_now(void)
{
    s_save_due = false;
    char path[SETTINGS_PATH_MAX];
    if (!pl_path(&s_pl, (uint16_t)s_cur, path, sizeof(path))) return;     // no list, or a very long name
    const uint32_t off = s_opened ? mp3s_offset(&s_mp3) : s_resume_off;
    const uint32_t ms = s_opened ? mp3s_ms(&s_mp3) : s_resume_ms;
    if (settings_save_track(path, off, ms) != ESP_OK) ESP_LOGW(TAG, "could not save the place");
}

static void show_track(void)
{
    char t[sizeof(s_st.title)] = "";
    if (s_pl.count) {
        strlcpy(t, pl_name(&s_pl, (uint16_t)s_cur), sizeof(t));
        const size_t n = strlen(t);
        if (n > 4 && pl_is_mp3(t)) t[n - 4] = 0;
    }
    STATUS(strcpy(s_st.title, t); s_st.title_id++; s_st.track = s_cur; s_st.tracks = s_pl.count;
           s_st.elapsed_ms = s_opened ? mp3s_ms(&s_mp3) : s_resume_ms;
           s_st.total_ms = s_opened ? s_mp3.duration_ms : 0);
}

static void set_playing(bool on)
{
    s_playing = on;
    STATUS(s_st.playing = on);
}

static void card_failed(void)
{
    ESP_LOGW(TAG, "card read failed");
    set_playing(false);
    close_track();
    STATUS(s_st.card_error = true);
}

// Opens s_cur at the resume point.
static mp3s_result_t open_track(void)
{
    char path[SETTINGS_PATH_MAX + 4] = CARD_ROOT;
    close_track();
    if (!pl_path(&s_pl, (uint16_t)s_cur, path + strlen(CARD_ROOT), SETTINGS_PATH_MAX)) return MP3S_BAD;
    struct stat st;
    s_fd = open(path, O_RDONLY);
    if (s_fd < 0 || fstat(s_fd, &st) != 0) return MP3S_IO_ERROR;
    const mp3s_io_t io = { file_read, file_seek, NULL, (uint32_t)st.st_size };
    const mp3s_result_t r = mp3s_open(&s_mp3, &io, s_resume_off, s_resume_ms);
    if (r != MP3S_FRAME) return r;
    s_opened = true;
    s_resume_off = s_resume_ms = 0;
    show_track();
    return MP3S_FRAME;
}

static void select_track(int index, int step)
{
    close_track();
    s_cur = index;
    s_step = step;
    s_resume_off = s_resume_ms = 0;
    show_track();
    save_soon();
}

// ------------------------------------------------ sound

static void quiet(void)
{
    if (s_sink == SINK_JACK && dac_is_open() && !s_muted) dac_mute(true);
    s_muted = true;
}

static void dac_failed(void)
{
    ESP_LOGE(TAG, "DAC fault");
    dac_close();
    s_muted = true;
    set_playing(false);
    STATUS(s_st.dac_fault = true);
}

static bool dac_ready(void)
{
    if (dac_is_open()) return true;
    s_muted = true;
    if (dac_open(44100, s_vol_jack) != ESP_OK) {
        dac_failed();
        return false;
    }
    STATUS(s_st.dac_fault = false);
    return true;
}

// False when the output is stuck and a command is waiting: give the rest up.
static bool send(const int16_t *pcm, size_t n)
{
    const uint32_t t0 = board_ms();
    while (n) {
        int k;
        if (s_sink == SINK_JACK) {
            k = dac_write(pcm, n, 100);
            if (k < 0 || (k == 0 && board_ms() - t0 > 1000)) {
                dac_failed();
                return false;
            }
        } else {
            k = (int)bt_pcm_write(pcm, n, 100);
        }
        esp_task_wdt_reset();
        pcm += 2 * k;
        n -= (size_t)k;
        if (k == 0 && uxQueueMessagesWaiting(s_q)) return false;
    }
    return true;
}

static void output(int16_t *pcm, size_t n, uint32_t hz)
{
    const bool jack = s_sink == SINK_JACK;
    const uint32_t rate = jack ? dac_rate_for(hz) : BT_PCM_RATE;
    if (jack) {
        if (dac_set_rate(rate) != ESP_OK || (s_muted && dac_mute(false) != ESP_OK)) {
            dac_failed();
            return;
        }
        s_muted = false;
    }
    if (rate == hz) {
        if (!jack) vol_apply(pcm, n, &s_bt_gain, bt_has_volume() ? 32768 : vol_gain_q15(s_vol_bt));
        send(pcm, n);
        return;
    }
    if (s_rs.in_rate != hz || s_rs.out_rate != rate) rs_init(&s_rs, hz, rate);
    for (;;) {
        size_t used;
        const size_t m = rs_process(&s_rs, pcm, n, &used, s_out, OUT_FRAMES);
        pcm += 2 * used;
        n -= used;
        if (m == 0) return;
        if (!jack) vol_apply(s_out, m, &s_bt_gain, bt_has_volume() ? 32768 : vol_gain_q15(s_vol_bt));
        if (!send(s_out, m)) return;
    }
}

static void play_step(void)
{
    mp3s_result_t r = MP3S_FRAME;
    int n = 0;
    uint32_t hz = 0;
    if (!s_opened) r = open_track();
    if (r == MP3S_FRAME) r = mp3s_next(&s_mp3, s_pcm, &n, &hz);

    switch (r) {
    case MP3S_FRAME:
        s_bad_run = 0;
        STATUS(s_st.elapsed_ms = mp3s_ms(&s_mp3));
        output(s_pcm, (size_t)n, hz);
        break;
    case MP3S_END: {
        const bool last = s_cur == s_pl.count - 1;
        select_track(pl_next(s_pl.count, s_cur), 1);
        if (last) {                                // the whole card has been played
            quiet();
            set_playing(false);
        }
        break;
    }
    case MP3S_BAD:
        ESP_LOGW(TAG, "skipping an unplayable file: %s", pl_name(&s_pl, (uint16_t)s_cur));
        if (++s_bad_run >= s_pl.count) {
            s_bad_run = 0;
            set_playing(false);
            close_track();
            STATUS(s_st.nothing_playable = true);
        } else {
            select_track(s_step < 0 ? pl_prev(s_pl.count, s_cur) : pl_next(s_pl.count, s_cur), s_step);
        }
        break;
    case MP3S_IO_ERROR:
        card_failed();
        break;
    }
}

// ------------------------------------------------ commands

static void on_progress(int percent) { STATUS(s_st.update_percent = percent); }

static void attach(bool update_ok)
{
    atomic_store(&s_detached, false);              // before the first touch of a card pin
    pl_init(&s_pl, s_arena, ARENA_BYTES, s_dirs, MAX_DIRS, s_tracks, MAX_TRACKS);
    s_cur = 0;
    STATUS(s_st.card = CARD_LOADING; s_st.card_error = s_st.nothing_playable = s_st.update_rejected = s_st.update_needs_battery = false);

    const esp_err_t e = card_mount();
    if (e != ESP_OK) {
        // ESP_FAIL: the card answers, but it has no FAT file system (exFAT, for example).
        STATUS(s_st.card = e == ESP_FAIL ? CARD_UNREADABLE : CARD_ABSENT);
        show_track();
        return;
    }
    struct stat st;
    if (!update_ok && stat(CARD_ROOT "/zexa.bin", &st) == 0) {
        STATUS(s_st.update_needs_battery = true);
    } else {
        const update_result_t u = update_from_card(on_progress);
        STATUS(s_st.update_percent = -1; s_st.update_ready = u == UPDATE_READY; s_st.update_rejected = u == UPDATE_REJECTED);
        if (u == UPDATE_READY) return;
    }
    if (card_scan(&s_pl) != ESP_OK) {
        card_unmount();
        STATUS(s_st.card = CARD_UNREADABLE);
        show_track();
        return;
    }
    char path[SETTINGS_PATH_MAX];
    uint32_t off, ms;
    if (settings_load_track(path, sizeof(path), &off, &ms)) {
        const int i = pl_find(&s_pl, path);
        if (i >= 0) {
            s_cur = i;
            s_resume_off = off;
            s_resume_ms = ms;
        }
    }
    show_track();
    if (s_pl.count && open_track() == MP3S_IO_ERROR) card_failed();       // for the length; still paused
    STATUS(s_st.card = CARD_READY; s_st.list_full = s_pl.truncated);
}

static void detach(void)
{
    quiet();
    if (s_pl.count) save_now();
    close_track();
    set_playing(false);
    card_unmount();
    s_pl.count = 0;
    s_resume_off = s_resume_ms = 0;
    STATUS(s_st.card = CARD_ABSENT; s_st.card_error = false);
    show_track();
    atomic_store(&s_detached, true);
}

static void want_play(bool on)
{
    if (on == s_playing) return;
    if (on && (!s_pl.count || !card_mounted())) return;
    STATUS(s_st.nothing_playable = false);
    if (on && s_sink == SINK_JACK && !dac_ready()) return;
    set_playing(on);
    if (!on) {
        quiet();
        save_soon();
    }
}

static void skip(int step)
{
    if (!s_pl.count) return;
    if (s_playing) quiet();
    const uint32_t ms = s_opened ? mp3s_ms(&s_mp3) : s_resume_ms;
    const int to = step > 0 ? pl_next(s_pl.count, s_cur)
                            : pl_prev_restarts(ms) ? s_cur : pl_prev(s_pl.count, s_cur);
    select_track(to, step);
    if (!s_playing && open_track() == MP3S_IO_ERROR) card_failed();
}

static void set_sink(player_sink_t k)
{
    if (k == s_sink) return;
    quiet();
    if (k != SINK_JACK) dac_close();               // also gives its buffers back before Bluetooth starts
    s_sink = k;
    s_bt_gain = 0;                                 // fade in
    if (k == SINK_JACK) dac_ready();
}

static void handle(const cmd_t *c)
{
    switch ((cmd_type_t)c->type) {
    case C_TOGGLE: want_play(!s_playing); break;
    case C_PLAY:   want_play(true); break;
    case C_PAUSE:  want_play(false); break;
    case C_NEXT:   skip(1); break;
    case C_PREV:   skip(-1); break;
    case C_SINK:   set_sink((player_sink_t)c->a); break;
    case C_VOLUME:
        if (c->a != s_vol_jack && dac_is_open() && dac_set_volume(c->a) != ESP_OK) dac_failed();
        s_vol_jack = c->a;
        s_vol_bt = c->b;
        break;
    case C_ATTACH: attach(c->a); break;
    case C_DETACH: detach(); break;
    }
}

static void task(void *arg)
{
    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    for (;;) {
        const bool run = s_playing && (s_sink == SINK_JACK || s_sink == SINK_BT);
        cmd_t c;
        if (xQueueReceive(s_q, &c, run ? 0 : pdMS_TO_TICKS(200)) == pdTRUE) {
            handle(&c);
            atomic_fetch_add(&s_done, 1);
        } else if (run) {
            play_step();
        }
        if (s_save_due && board_ms() - s_save_from >= SAVE_DELAY_MS) save_now();
        esp_task_wdt_reset();
    }
}

// ------------------------------------------------ called from the main task

static void cmd(cmd_type_t t, int a, int b)
{
    const cmd_t c = { (uint8_t)t, (uint8_t)a, (uint8_t)b };
    atomic_fetch_add(&s_sent, 1);
    // Sink and card changes must not be lost. The queue only fills while the task is busy
    // for seconds (update, big scan), and the watchdog catches it if it never comes back.
    const bool must = t == C_SINK || t == C_ATTACH || t == C_DETACH || t == C_VOLUME;
    for (;;) {
        if (xQueueSend(s_q, &c, must ? pdMS_TO_TICKS(1000) : 0) == pdTRUE) return;
        if (!must) break;
        esp_task_wdt_reset();
    }
    atomic_fetch_sub(&s_sent, 1);                  // a button press during a long job: drop it
}

void player_play_pause(void) { cmd(C_TOGGLE, 0, 0); }
void player_play(bool on) { cmd(on ? C_PLAY : C_PAUSE, 0, 0); }
void player_next(void) { cmd(C_NEXT, 0, 0); }
void player_prev(void) { cmd(C_PREV, 0, 0); }
void player_set_sink(player_sink_t s) { cmd(C_SINK, s, 0); }
void player_set_volume(int j, int b) { cmd(C_VOLUME, j, b); }
void player_card(bool on, bool update_ok) { cmd(on ? C_ATTACH : C_DETACH, update_ok, 0); }
bool player_idle(void) { return atomic_load(&s_sent) == atomic_load(&s_done); }
bool player_card_detached(void) { return player_idle() && atomic_load(&s_detached); }

player_status_t player_status(void)
{
    player_status_t s;
    STATUS(s = s_st);
    return s;
}

esp_err_t player_start(int vol_jack, int vol_bt)
{
    s_vol_jack = vol_jack;
    s_vol_bt = vol_bt;
    s_lock = xSemaphoreCreateMutexStatic(&s_lock_mem);
    s_q = xQueueCreateStatic(16, sizeof(cmd_t), s_q_store, &s_q_mem);
    // Taken once and kept. They do not fit beside Bluetooth's static data, whose region is
    // smaller than the heap's.
    StackType_t *stack = heap_caps_malloc(STACK_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    s_arena = malloc(ARENA_BYTES);
    s_tracks = malloc(MAX_TRACKS * sizeof(*s_tracks));
    if (!stack || !s_arena || !s_tracks) return ESP_ERR_NO_MEM;
    pl_init(&s_pl, s_arena, ARENA_BYTES, s_dirs, MAX_DIRS, s_tracks, MAX_TRACKS);
    // Core 1: Bluetooth runs on core 0.
    return xTaskCreateStaticPinnedToCore(task, "player", STACK_BYTES, NULL, 10, stack, &s_tcb, 1) ? ESP_OK : ESP_FAIL;
}
