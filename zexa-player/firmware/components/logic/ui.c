#include "ui.h"
#include "volume.h"
#include <stdio.h>
#include <string.h>

#define BOX_GLYPH (95 + 96)

static const uint8_t ICON_PLAY[8]  = { 0x00, 0x7f, 0x7f, 0x3e, 0x3e, 0x1c, 0x1c, 0x08 };
static const uint8_t ICON_PAUSE[8] = { 0x00, 0x7f, 0x7f, 0x00, 0x00, 0x7f, 0x7f, 0x00 };
static const uint8_t ICON_BT[8]    = { 0x00, 0x22, 0x14, 0x7f, 0x2a, 0x14, 0x00, 0x00 };
static const uint8_t ICON_VOL[8]   = { 0x00, 0x1c, 0x1c, 0x3e, 0x7f, 0x00, 0x14, 0x08 };

static uint32_t next_char(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t c = *p++;
    int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (c >= 0x80) c = more ? c & (0x3fu >> more) : 0xfffd;
    while (more-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
    *s = (const char *)p;
    return c;
}

int ui_glyphs(const char *s)
{
    int n = 0;
    while (*s) {
        next_char(&s);
        n++;
    }
    return n;
}

static const uint8_t *glyph(uint32_t c)
{
    if (c >= 0x20 && c <= 0x7e) return font8x8[c - 0x20];
    if (c >= 0xa0 && c <= 0xff) return font8x8[95 + c - 0xa0];
    return font8x8[BOX_GLYPH];           // no kana or kanji in this font
}

static void put(uint8_t *fb, int x, int page, const uint8_t g[8])
{
    for (int i = 0; i < 8; i++)
        if (x + i >= 0 && x + i < UI_W) fb[page * UI_W + x + i] |= g[i];
}

static int text(uint8_t *fb, int x, int page, const char *s)
{
    while (*s) {
        put(fb, x, page, glyph(next_char(&s)));
        x += 8;
    }
    return x;
}

static void text_tall(uint8_t *fb, int x, int page, const char *s)
{
    while (*s) {
        const uint8_t *g = glyph(next_char(&s));
        for (int i = 0; i < 8; i++, x++) {
            if (x < 0 || x >= UI_W) continue;
            uint16_t v = 0;
            for (int b = 0; b < 8; b++)
                if (g[i] >> b & 1) v |= (uint16_t)(3u << (2 * b));
            fb[page * UI_W + x] |= (uint8_t)v;
            fb[(page + 1) * UI_W + x] |= (uint8_t)(v >> 8);
        }
    }
}

// Long titles wait, slide to the end, wait, and start again.
static int scroll(int width, uint32_t ms)
{
    const int over = width - UI_W;
    if (over <= 0) return 0;
    const uint32_t wait = 1500, per_px = 30, slide = (uint32_t)over * per_px;
    const uint32_t t = ms % (2 * wait + slide);
    if (t < wait) return 0;
    return t < wait + slide ? (int)((t - wait) / per_px) : over;
}

static void title(uint8_t *fb, const char *s, uint32_t ms, int page)
{
    const int w = ui_glyphs(s) * 8;
    text_tall(fb, w <= UI_W ? (UI_W - w) / 2 : -scroll(w, ms), page, s);
}

static void centred(uint8_t *fb, int page, const char *s)
{
    const int w = ui_glyphs(s) * 8;
    text(fb, w < UI_W ? (UI_W - w) / 2 : 0, page, s);
}

static void battery_icon(uint8_t *fb, int pct, bool low, uint32_t ms)
{
    if (pct < 0 || (low && ms / 500 % 2)) return;
    uint8_t *p = fb + UI_W - 16;
    const int fill = (pct * 11 + 50) / 100;
    for (int i = 0; i < 13; i++)
        p[i] |= (i == 0 || i == 12) ? 0x7e : (uint8_t)(0x42 | (i <= fill ? 0x3c : 0));
    p[13] |= 0x18;
    p[14] |= 0x18;
}

static void fmt_time(char *out, size_t n, uint32_t ms)
{
    const unsigned s = (unsigned)(ms / 1000);
    if (s >= 3600) snprintf(out, n, "%u:%02u:%02u", s / 3600 % 100, s / 60 % 60, s % 60);
    else snprintf(out, n, "%u:%02u", s / 60, s % 60);
}

void ui_draw(uint8_t fb[UI_FB_SIZE], const ui_model_t *m)
{
    char a[16], b[16], line[40];
    if (m->screen == UI_SPLASH) {
        memcpy(fb, splash_bits, UI_FB_SIZE);
        return;
    }
    memset(fb, 0, UI_FB_SIZE);
    battery_icon(fb, m->battery, m->battery_low, m->anim_ms);

    if (m->screen == UI_USB) {
        text(fb, 0, 0, "USB");
        title(fb, "USB drive", m->anim_ms, 1);
        centred(fb, 3, "eject, then pull");
        return;
    }
    if (m->bt == UI_BT_ON || (m->bt == UI_BT_BUSY && m->anim_ms / 400 % 2 == 0))
        put(fb, UI_W - 28, 0, ICON_BT);
    if (m->screen == UI_MESSAGE) {
        title(fb, m->title ? m->title : "", m->anim_ms, 1);
        if (m->sub) centred(fb, 3, m->sub);
        return;
    }

    put(fb, 0, 0, m->playing ? ICON_PLAY : ICON_PAUSE);
    fmt_time(a, sizeof(a), m->elapsed_ms);
    fmt_time(b, sizeof(b), m->total_ms);
    if (m->total_ms && strlen(a) + strlen(b) < 10) snprintf(line, sizeof(line), "%s/%s", a, b);
    else snprintf(line, sizeof(line), "%s", a);
    text(fb, 11, 0, line);

    title(fb, m->title ? m->title : "", m->anim_ms, 1);

    put(fb, 0, 3, ICON_VOL);
    for (int i = 0; i < VOL_MAX * 3 / 2; i++)               // bar, 1.5 px per step
        fb[3 * UI_W + 10 + i] |= i < m->volume * 3 / 2 ? 0x3c : 0x10;
    if (m->tracks > 0) {
        snprintf(line, sizeof(line), "%d/%d", m->track, m->tracks);
        text(fb, UI_W - 8 * (int)strlen(line), 3, line);
    }
}
