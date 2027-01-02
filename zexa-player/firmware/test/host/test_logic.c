// Host tests for components/logic. Run ./run.sh
#include "check.h"
#include "battery.h"
#include "buttons.h"
#include "dac_pll.h"
#include "handover.h"
#include "mp3info.h"
#include "playlist.h"
#include "resample.h"
#include "ui.h"
#include "volume.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int g_checks, g_fails;

// ---------------------------------------------------------------- buttons
typedef struct { buttons_t b; uint32_t now; int n[16]; } btn_rig_t;

static void hold(btn_rig_t *r, uint8_t mask, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10) {
        btn_event_t ev[BTN_COUNT];
        const int n = btn_step(&r->b, r->now, mask, ev);
        for (int i = 0; i < n; i++) r->n[ev[i]]++;
        r->now += 10;
    }
}

static void test_buttons(uint32_t start)
{
    const uint8_t P = BTN_MASK(BTN_PLAY);
    btn_rig_t r = { .now = start };
    btn_init(&r.b, r.now, 0);
    hold(&r, 0, 100);
    hold(&r, P, 20);  hold(&r, 0, 100);             // bounce
    for (int i = 0; i < 16; i++) CHECK_EQ(r.n[i], 0);
    hold(&r, P, 200); hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_PLAY_SHORT], 1);
    hold(&r, P, 1500);
    CHECK_EQ(r.n[BTN_EV_PLAY_HINT], 1);
    CHECK_EQ(r.n[BTN_EV_PLAY_LONG], 0);             // only on release
    hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_PLAY_LONG], 1);
    hold(&r, P, 5000); hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_PLAY_OFF], 1);
    CHECK_EQ(r.n[BTN_EV_PLAY_LONG], 1);             // holding for off never toggles Bluetooth
    CHECK_EQ(r.n[BTN_EV_PLAY_SHORT], 1);

    hold(&r, BTN_MASK(BTN_VOLUP), 200); hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_VOL_UP], 1);
    hold(&r, BTN_MASK(BTN_VOLDN), 1000); hold(&r, 0, 200);
    CHECK(r.n[BTN_EV_VOL_DOWN] >= 4 && r.n[BTN_EV_VOL_DOWN] <= 7);
    hold(&r, BTN_MASK(BTN_NEXT), 3000); hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_NEXT], 1);                  // no repeat
    hold(&r, BTN_MASK(BTN_PREV) | BTN_MASK(BTN_NEXT), 100); hold(&r, 0, 100);
    CHECK_EQ(r.n[BTN_EV_PREV], 1);
    CHECK_EQ(r.n[BTN_EV_NEXT], 2);

    btn_rig_t w = { .now = start };                 // the press that woke the board
    btn_init(&w.b, w.now, P);
    hold(&w, P, 6000); hold(&w, 0, 100);
    for (int i = 0; i < 16; i++) CHECK_EQ(w.n[i], 0);
    hold(&w, P, 100); hold(&w, 0, 100);
    CHECK_EQ(w.n[BTN_EV_PLAY_SHORT], 1);
}

// ---------------------------------------------------------------- playlist
static void test_playlist(void)
{
    static char arena[65536];
    static uint16_t dirs[64];
    static pl_track_t tracks[3000];
    playlist_t pl;
    char p[256];

    CHECK(pl_natcmp("2.mp3", "10.mp3") < 0);
    CHECK(pl_natcmp("track 09", "track 9") < 0);    // equal number: falls back to bytes
    CHECK(pl_natcmp("a", "B") < 0);
    CHECK(pl_natcmp("/A", "/A/B") < 0);
    CHECK(pl_natcmp("/A/Z", "/A B") < 0);
    CHECK_EQ(pl_natcmp("x1", "x1"), 0);
    CHECK(pl_natcmp("99999999999999999999998", "99999999999999999999999") < 0);
    CHECK(pl_is_mp3("a.mp3") && pl_is_mp3("A.MP3"));
    CHECK(!pl_is_mp3("._a.mp3") && !pl_is_mp3(".mp3") && !pl_is_mp3("a.mp4") && !pl_is_mp3("mp3"));
    CHECK(pl_skip_dir(".Trashes") && pl_skip_dir("System Volume Information") && !pl_skip_dir("Rock"));

    pl_init(&pl, arena, sizeof(arena), dirs, 64, tracks, 3000);
    CHECK(pl_add_dir(&pl, 0, "Beta"));
    CHECK(pl_add_dir(&pl, 0, "alpha"));
    CHECK(pl_add_dir(&pl, 2, "CD2"));
    pl_add_track(&pl, 1, "1.mp3");
    pl_add_track(&pl, 3, "1.mp3");
    pl_add_track(&pl, 2, "10 x.mp3");
    pl_add_track(&pl, 2, "9 x.mp3");
    pl_add_track(&pl, 0, "zz.mp3");
    pl_sort(&pl);
    static const char *const want[] = { "/zz.mp3", "/alpha/9 x.mp3", "/alpha/10 x.mp3", "/alpha/CD2/1.mp3", "/Beta/1.mp3" };
    for (int i = 0; i < 5; i++) {
        CHECK(pl_path(&pl, (uint16_t)i, p, sizeof(p)));
        CHECK(strcmp(p, want[i]) == 0);
        CHECK_EQ(pl_find(&pl, want[i]), i);
    }
    CHECK_EQ(pl_find(&pl, "/alpha/nope.mp3"), -1);
    CHECK_EQ(pl_find(&pl, ""), -1);
    CHECK(!pl_path(&pl, 1, p, 5));                  // too small
    CHECK(!pl_path(&pl, 5, p, sizeof(p)));
    CHECK_EQ(pl_next(5, 4), 0);
    CHECK_EQ(pl_prev(5, 0), 4);
    CHECK_EQ(pl_next(0, 0), -1);
    CHECK_EQ(pl_next(1, 0), 0);
    CHECK(!pl_prev_restarts(3000) && pl_prev_restarts(3001));

    pl_init(&pl, arena, sizeof(arena), dirs, 64, tracks, 3000);     // big shuffle
    for (int i = 0; i < 2999; i++) {
        snprintf(p, sizeof(p), "Song %d.mp3", i * 1999 % 2999);
        CHECK(pl_add_track(&pl, 0, p));
    }
    pl_sort(&pl);
    int bad = 0;
    for (int i = 0; i < 2999; i++) {
        snprintf(p, sizeof(p), "Song %d.mp3", i);
        bad += strcmp(pl_name(&pl, (uint16_t)i), p) != 0;
    }
    CHECK_EQ(bad, 0);

    pl_init(&pl, arena, 64, dirs, 2, tracks, 3000);                 // limits
    CHECK(pl_add_dir(&pl, 0, "d"));
    CHECK(!pl_add_dir(&pl, 0, "e"));
    CHECK(pl.truncated);
    while (pl_add_track(&pl, 0, "abcdefgh.mp3")) { }
    CHECK(pl.used <= 64 && pl.count == 4);
    pl_init(&pl, arena, sizeof(arena), dirs, 64, tracks, 0);
    pl_sort(&pl);
    CHECK_EQ(pl_find(&pl, "/a.mp3"), -1);
}

// ---------------------------------------------------------------- DAC PLL
static void test_pll(void)
{
    static const uint32_t rates[] = { 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000 };
    for (unsigned i = 0; i < 8; i++) {
        dac_pll_t c;
        const bool ok = dac_pll_solve(rates[i], &c);
        CHECK(ok);
        CHECK(ok && dac_pll_check(rates[i], &c));
        if (ok) printf("  %5u Hz: P=1 R=%u J=%-2u NDAC=%u MDAC=%u DOSR=%u, PLL %.3f MHz\n", (unsigned)rates[i],
                       c.r, c.j, c.ndac, c.mdac, c.dosr, rates[i] * 64.0 * c.r * c.j / 1e6);
    }
    dac_pll_t c;
    dac_pll_solve(44100, &c);                        // Table 6-28, 2.8224 MHz row
    CHECK(c.r == 3 && c.j == 10 && c.dosr == 128 && c.ndac * c.mdac == 15);
    dac_pll_solve(48000, &c);                        // 3.072 MHz row
    CHECK(c.r == 4 && c.j == 7 && c.dosr == 128 && c.ndac * c.mdac == 14);
    CHECK(!dac_pll_solve(0, &c));
    CHECK(!dac_pll_solve(96000, &c));
    c = (dac_pll_t){ .p = 1, .r = 1, .j = 4, .ndac = 1, .mdac = 2, .dosr = 128 };
    CHECK(!dac_pll_check(44100, &c));                // PLL far too slow
    CHECK_EQ(dac_rate_for(8000), 16000);
    CHECK_EQ(dac_rate_for(11025), 11025);
}

// ---------------------------------------------------------------- resampler
static double tone_snr(uint32_t in_rate, uint32_t out_rate, double hz, size_t *made)
{
    static int16_t in[2 * 48000], out[2 * 50000];
    static resampler_t r;
    for (uint32_t i = 0; i < in_rate; i++) {
        in[2 * i] = (int16_t)lrint(20000 * sin(2 * M_PI * hz * i / in_rate));
        in[2 * i + 1] = (int16_t)-in[2 * i];
    }
    rs_init(&r, in_rate, out_rate);
    size_t pos = 0, n = 0;
    while (pos < in_rate) {                          // awkward block sizes
        size_t used, want = 577;
        if (want > in_rate - pos) want = in_rate - pos;
        n += rs_process(&r, in + 2 * pos, want, &used, out + 2 * n, 131);
        pos += used;
    }
    *made = n;
    // Fit sin and cos at hz, and call what is left noise.
    double ss = 0, cc = 0, e = 0, x = 0;
    const size_t a = 1000, b = a + out_rate / 2;
    for (size_t i = a; i < b; i++) {
        const double w = 2 * M_PI * hz * i / out_rate;
        ss += out[2 * i] * sin(w);
        cc += out[2 * i] * cos(w);
    }
    ss *= 2.0 / (b - a);
    cc *= 2.0 / (b - a);
    for (size_t i = a; i < b; i++) {
        const double w = 2 * M_PI * hz * i / out_rate, f = ss * sin(w) + cc * cos(w);
        x += f * f;
        e += (out[2 * i] - f) * (out[2 * i] - f);
        if (abs(out[2 * i] + out[2 * i + 1]) > 1) return -1;   // channels must match
    }
    const double gain = sqrt(ss * ss + cc * cc) / 20000;
    if (gain < 0.9 || gain > 1.05) return -2;
    return 10 * log10(x / e);
}

static void test_resampler(void)
{
    static const uint32_t rates[] = { 8000, 11025, 16000, 22050, 24000, 32000, 48000 };
    for (unsigned i = 0; i < 7; i++) {
        size_t made;
        const double s = tone_snr(rates[i], 44100, 1000, &made);
        printf("  %5u -> 44100 Hz: 1 kHz SNR %.1f dB\n", (unsigned)rates[i], s);
        CHECK(s > 55);
        CHECK(labs((long)made - 44100) <= 8);        // no drift in one second
    }
    size_t made;
    CHECK(tone_snr(8000, 16000, 1000, &made) > 55);
    CHECK(tone_snr(48000, 44100, 10000, &made) > 50);

    static resampler_t r;                            // full-scale square must clip, not wrap
    int16_t in[256], out[256];
    for (int i = 0; i < 128; i++) in[2 * i] = in[2 * i + 1] = i / 16 % 2 ? 32767 : -32768;
    size_t used;
    rs_init(&r, 48000, 44100);
    const size_t n = rs_process(&r, in, 128, &used, out, 128);
    bool ok = n > 100;
    for (size_t i = 24; i < n; i++) ok = ok && abs(out[2 * i]) > 15000 * (abs(out[2 * i] - out[2 * i - 2]) < 3000);
    CHECK(ok);
    CHECK_EQ(rs_process(&r, in, 0, &used, out, 0), 0);
    CHECK_EQ(used, 0);
}

// ---------------------------------------------------------------- battery
static void test_battery(void)
{
    CHECK_EQ(batt_percent(0), 0);
    CHECK_EQ(batt_percent(3400), 0);
    CHECK_EQ(batt_percent(4170), 100);
    CHECK_EQ(batt_percent(5000), 100);
    for (int mv = 3000; mv < 4300; mv++) CHECK(batt_percent(mv) <= batt_percent(mv + 1));

    battery_t b;
    uint32_t t = 0xffffff00u;                        // across rollover
    batt_init(&b);
    CHECK_EQ(batt_update(&b, t, 3800, false), BATT_OK);
    CHECK_EQ(batt_update(&b, t += 1000, 3300, false), BATT_OK);      // one dip is smoothed away
    for (int i = 0; i < 20; i++) batt_update(&b, t += 1000, 3500, false);
    CHECK_EQ(b.level, BATT_LOW);
    for (int i = 0; i < 20; i++) batt_update(&b, t += 1000, 3580, false);
    CHECK_EQ(b.level, BATT_LOW);                     // hysteresis
    for (int i = 0; i < 20; i++) batt_update(&b, t += 1000, 3700, false);
    CHECK_EQ(b.level, BATT_OK);
    for (int i = 0; i < 12; i++) batt_update(&b, t += 1000, 3300, false);
    CHECK_EQ(b.level, BATT_LOW);
    for (int i = 0; i < 12; i++) batt_update(&b, t += 1000, 3300, false);
    CHECK_EQ(b.level, BATT_EMPTY);
    CHECK_EQ(batt_update(&b, t += 1000, 3300, true), BATT_OK);
}

// ---------------------------------------------------------------- USB handover
// The rig plays the player's part and checks the safety rules on every step.
typedef struct {
    handover_t h;
    uint32_t now;
    bool usb, attached, player_dead;
    int usb_phases, player_phases;
    ho_out_t prev;
    uint32_t off_at;
    bool off_since_change;
} ho_rig_t;

static void ho_run(ho_rig_t *r, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10, r->now += 10) {
        const ho_out_t o = ho_step(&r->h, r->now, r->usb, !r->attached);
        CHECK(!(o.reader_run && r->attached));       // never two owners
        CHECK(!(o.reader_run && o.player_card));
        CHECK(!(o.reader_run && !o.sd_power));       // never lift reset on an unpowered chip
        CHECK(!(r->attached && !o.sd_power));        // never drive an unpowered card
        CHECK(!(r->prev.reader_run && !o.sd_power)); // reset before power off
        if (!o.sd_power) {
            if (r->prev.sd_power) r->off_at = r->now;
            r->off_since_change = true;
        } else if (!r->prev.sd_power && r->off_at) {
            CHECK((uint32_t)(r->now - r->off_at) >= HO_OFF_MS);
        }
        if (o.reader_run && !r->prev.reader_run) { r->usb_phases++; CHECK(r->off_since_change); r->off_since_change = false; }
        if (o.player_card && !r->prev.player_card) { r->player_phases++; CHECK(r->off_since_change); r->off_since_change = false; }
        // The player follows, one step late.
        if (!r->player_dead) r->attached = o.player_card;
        r->prev = o;
    }
}

static ho_rig_t ho_rig(bool usb, uint32_t start)
{
    ho_rig_t r = { .now = start, .usb = usb, .off_since_change = true };
    ho_init(&r.h, r.now, usb);
    return r;
}

static void test_handover(uint32_t start)
{
    ho_rig_t r = ho_rig(false, start);
    ho_run(&r, 1000);
    CHECK_EQ(r.h.state, HO_PLAYER);
    r.usb = true; ho_run(&r, 100); r.usb = false; ho_run(&r, 1000);          // glitch
    CHECK_EQ(r.usb_phases, 0);
    CHECK_EQ(r.player_phases, 1);
    r.usb = true; ho_run(&r, 2000);
    CHECK_EQ(r.h.state, HO_USB);
    r.usb = false; ho_run(&r, 100); r.usb = true; ho_run(&r, 1000);          // glitch
    CHECK_EQ(r.usb_phases, 1);
    r.usb = false; ho_run(&r, 2000);
    CHECK_EQ(r.h.state, HO_PLAYER);
    CHECK_EQ(r.player_phases, 2);

    ho_rig_t b = ho_rig(true, start);                                        // boot on USB
    ho_run(&b, 1000);
    CHECK_EQ(b.h.state, HO_USB);
    CHECK_EQ(b.player_phases, 0);

    ho_rig_t c = ho_rig(false, start);                                       // unplugged again at every instant
    ho_run(&c, 1000);
    for (uint32_t d = 250; d < 900; d += 10) {
        c.usb = true; ho_run(&c, d); c.usb = false; ho_run(&c, 2000);
        CHECK_EQ(c.h.state, HO_PLAYER);
    }
    ho_power_cycle(&c.h); ho_run(&c, 2000);
    CHECK_EQ(c.h.state, HO_PLAYER);
    c.usb = true; ho_run(&c, 2000);
    ho_power_cycle(&c.h); ho_run(&c, 1000);
    CHECK_EQ(c.h.state, HO_USB);                                             // ignored on USB
    ho_sleep(&c.h); ho_run(&c, 1000);
    CHECK_EQ(c.h.state, HO_SLEEP);
    CHECK(!c.prev.sd_power && !c.prev.reader_run);

    for (uint32_t d = 0; d < 1000; d += 10) {                                // sleep asked at every instant of boot
        ho_rig_t s = ho_rig(false, start);
        ho_run(&s, d); ho_sleep(&s.h); ho_run(&s, 1000);
        CHECK_EQ(s.h.state, HO_SLEEP);
    }

    ho_rig_t x = ho_rig(false, start);                                       // the player hangs
    ho_run(&x, 1000);
    x.player_dead = true; x.usb = true;
    ho_run(&x, HO_STUCK_MS);
    CHECK_EQ(x.h.state, HO_DETACH);
    CHECK_EQ(x.usb_phases, 0);
    ho_run(&x, 1000);
    CHECK(ho_stuck(&x.h, x.now));

    ho_rig_t f = ho_rig(false, start);                                       // random plugging
    srand(1);
    for (int i = 0; i < 2000; i++) {
        f.usb = rand() & 1;
        if (rand() % 20 == 0) ho_power_cycle(&f.h);
        ho_run(&f, (uint32_t)(rand() % 60) * 10);
    }
}

// ---------------------------------------------------------------- MP3 headers
static void test_mp3info(void)
{
    uint8_t id3[10] = { 'I', 'D', '3', 4, 0, 0, 0, 0, 2, 1 };
    CHECK_EQ(mp3_id3v2_size(id3, 10), 10 + 257);
    id3[5] = 0x10;
    CHECK_EQ(mp3_id3v2_size(id3, 10), 20 + 257);
    id3[7] = 0x80;
    CHECK_EQ(mp3_id3v2_size(id3, 10), 0);
    CHECK_EQ(mp3_id3v2_size(id3, 9), 0);

    mp3_frame_t f;
    CHECK(mp3_parse_frame((const uint8_t[]){ 0xff, 0xfb, 0x90, 0x00 }, &f));
    CHECK(f.hz == 44100 && f.kbps == 128 && f.bytes == 417 && f.samples == 1152 && f.channels == 2);
    CHECK(mp3_parse_frame((const uint8_t[]){ 0xff, 0xf3, 0x82, 0xc0 }, &f));
    CHECK(f.hz == 22050 && f.kbps == 64 && f.bytes == 209 && f.samples == 576 && f.channels == 1);
    CHECK(mp3_parse_frame((const uint8_t[]){ 0xff, 0xe3, 0x88, 0xc0 }, &f) && f.hz == 8000);
    CHECK(!mp3_parse_frame((const uint8_t[]){ 0xff, 0xff, 0xff, 0xff }, &f));
    CHECK(!mp3_parse_frame((const uint8_t[]){ 0xff, 0xfb, 0xfc, 0x00 }, &f));

    uint8_t buf[1000] = { 0xff, 0xfb, 0x90, 0x00 };
    CHECK_EQ(mp3_duration_ms(buf, sizeof(buf), 160000), 10000);              // 128 kbit/s
    memcpy(buf + 36, "Xing\0\0\0\1\0\0\x03\xe8", 12);
    CHECK_EQ(mp3_duration_ms(buf, sizeof(buf), 160000), 1000ull * 1152 * 1000 / 44100);
    CHECK_EQ(mp3_duration_ms(buf, 40, 160000), 10000);                       // truncated: no over-read
    memset(buf + 36, 0, 12);
    memcpy(buf + 36, "VBRI", 4);
    buf[53] = 100;
    CHECK_EQ(mp3_duration_ms(buf, sizeof(buf), 1), 100ull * 1152 * 1000 / 44100);

    uint8_t two[1000] = { 0 };
    memcpy(two + 100, "\xff\xfb\x90\x00", 4);
    memcpy(two + 517, "\xff\xfb\x90\x00", 4);
    CHECK_EQ(mp3_find_frame(two, sizeof(two)), 100);
    CHECK_EQ(mp3_find_frame(two, 500), -1);
    for (int i = 0; i < 20000; i++) {                                        // noise must be safe
        uint8_t n[64];
        for (int k = 0; k < 64; k++) n[k] = (uint8_t)(rand() >> 5 | (k < 2 ? 0xe0 : 0));
        mp3_duration_ms(n, (size_t)(rand() % 65), 1000);
        mp3_find_frame(n, (size_t)(rand() % 65));
        mp3_id3v2_size(n, (size_t)(rand() % 65));
    }
}

// ---------------------------------------------------------------- volume
static void test_volume(void)
{
    CHECK_EQ(vol_half_db(0), -1);
    CHECK_EQ(vol_half_db(VOL_MAX), 0);
    CHECK_EQ(vol_half_db(99), 0);
    CHECK(vol_half_db(1) <= 127);                    // fits the DAC's -63.5 dB range
    CHECK_EQ(vol_gain_q15(0), 0);
    CHECK_EQ(vol_gain_q15(VOL_MAX), 32768);
    for (int v = 0; v < VOL_MAX; v++) {
        CHECK(vol_gain_q15(v) < vol_gain_q15(v + 1));
        CHECK_EQ(vol_from_avrcp(vol_to_avrcp(v)), v);
    }
    CHECK_EQ(vol_to_avrcp(VOL_MAX), 127);
    int16_t pcm[4000];
    for (int i = 0; i < 4000; i++) pcm[i] = i & 1 ? 32767 : -32768;
    int32_t g = 32768;
    vol_apply(pcm, 2000, &g, 0);
    CHECK_EQ(g, 0);
    CHECK_EQ(pcm[3999], 0);
    bool smooth = true;
    for (int i = 2; i < 4000; i++) smooth = smooth && abs(pcm[i] - pcm[i - 2]) <= 34;
    CHECK(smooth);
}

// ---------------------------------------------------------------- screens
static void dump(const char *dir, const char *name, const ui_model_t *m)
{
    uint8_t fb[UI_FB_SIZE + 16];
    memset(fb, 0xa5, sizeof(fb));
    ui_draw(fb, m);
    bool guard = true;
    for (int i = 0; i < 16; i++) guard = guard && fb[UI_FB_SIZE + i] == 0xa5;
    CHECK(guard);
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.pbm", dir, name);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "P1\n%d %d\n", UI_W, UI_H);
    for (int y = 0; y < UI_H; y++)
        for (int x = 0; x < UI_W; x++) fprintf(f, "%d\n", fb[y / 8 * UI_W + x] >> (y % 8) & 1);
    fclose(f);
}

static void test_ui(const char *dir)
{
    CHECK_EQ(ui_glyphs("a\xc3\xa9\xe3\x82\xbc"), 3);
    CHECK_EQ(ui_glyphs("\xe3"), 1);                  // cut-off UTF-8 stays in bounds
    CHECK_EQ(ui_glyphs("\xff\xff"), 2);
    ui_model_t m = { .screen = UI_SPLASH };
    dump(dir, "1-splash", &m);
    m = (ui_model_t){ .screen = UI_PLAYER, .title = "07 Caf\xc3\xa9 del Mar (extended mix)", .playing = true,
                      .elapsed_ms = 83000, .total_ms = 245000, .track = 12, .tracks = 120, .volume = 18,
                      .battery = 70, .bt = UI_BT_ON, .anim_ms = 3000 };
    dump(dir, "2-player", &m);
    for (uint32_t t = 0; t < 20000; t += 37) { m.anim_ms = t; dump(dir, "2-player", &m); }
    m.title = "Short"; m.playing = false; m.elapsed_ms = 4000000; m.total_ms = 8000000; m.bt = UI_BT_OFF;
    m.anim_ms = 0;
    dump(dir, "3-paused", &m);
    m = (ui_model_t){ .screen = UI_USB, .battery = 40 };
    dump(dir, "4-usb", &m);
    m = (ui_model_t){ .screen = UI_MESSAGE, .title = "Pairing", .sub = "looking...", .battery = 5, .bt = UI_BT_BUSY };
    dump(dir, "5-message", &m);
}

int main(int argc, char **argv)
{
    test_buttons(1000);
    test_buttons(0xfffff000u);                       // millisecond counter rolls over
    test_playlist();
    test_pll();
    test_resampler();
    test_battery();
    test_handover(0);
    test_handover(0xfffffe00u);
    test_mp3info();
    test_volume();
    test_ui(argc > 1 ? argv[1] : "/tmp");
    printf("logic: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails != 0;
}
