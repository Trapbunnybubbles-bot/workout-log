// Host tests for the MP3 stream reader and the vendored decoder.
#include "check.h"
#include "mp3stream.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int g_checks, g_fails;

typedef struct { uint8_t *data; uint32_t size, pos; int fail_after; } mem_t;

static int rd(void *c, void *buf, size_t n)
{
    mem_t *m = c;
    if (m->fail_after >= 0 && m->fail_after-- == 0) return -1;
    if (n > 700) n = 700;                            // short reads are allowed
    if (n > m->size - m->pos) n = m->size - m->pos;
    memcpy(buf, m->data + m->pos, n);
    m->pos += (uint32_t)n;
    return (int)n;
}
static bool sk(void *c, uint32_t o) { mem_t *m = c; if (o > m->size) return false; m->pos = o; return true; }

static mem_t load(const char *name)
{
    char p[128];
    snprintf(p, sizeof(p), "samples/%s", name);
    FILE *f = fopen(p, "rb");
    if (!f) { printf("cannot open %s\n", p); exit(1); }
    mem_t m = { .data = malloc(1 << 20), .fail_after = -1 };
    m.size = (uint32_t)fread(m.data, 1, 1 << 20, f);
    fclose(f);
    return m;
}

typedef struct { mp3s_result_t end; long frames; uint32_t hz, dur, ms; double level; } res_t;

static mp3s_t s;
static int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];

static res_t play(mem_t *m, uint32_t off, uint32_t ms)
{
    res_t r = { 0 };
    m->pos = 0;
    r.end = mp3s_open(&s, &(mp3s_io_t){ rd, sk, m, m->size }, off, ms);
    double e = 0;
    while (r.end == MP3S_FRAME) {
        int n;
        uint32_t hz;
        r.end = mp3s_next(&s, pcm, &n, &hz);
        if (r.end != MP3S_FRAME) break;
        r.hz = hz;
        r.frames += n;
        for (int i = 0; i < n; i++) e += pcm[2 * i] * (double)pcm[2 * i + 1];
        CHECK(mp3s_offset(&s) <= m->size);
    }
    r.dur = s.duration_ms;
    r.ms = mp3s_ms(&s);
    r.level = r.frames ? sqrt(fabs(e) / r.frames) : 0;
    return r;
}

int main(void)
{
    static const struct { const char *f; uint32_t hz; } t[] = {
        { "cbr44s.mp3", 44100 }, { "vbr48s.mp3", 48000 }, { "mono22.mp3", 22050 },
        { "mono8.mp3", 8000 }, { "mono32.mp3", 32000 }, { "cbr320.mp3", 44100 },
    };
    for (int i = 0; i < 6; i++) {
        mem_t m = load(t[i].f);
        res_t r = play(&m, 0, 0);
        printf("  %-11s %5u Hz, %ld frames, %u ms (header says %u), level %.0f\n", t[i].f, (unsigned)r.hz,
               r.frames, (unsigned)r.ms, (unsigned)r.dur, r.level);
        CHECK_EQ(r.end, MP3S_END);
        CHECK_EQ(r.hz, t[i].hz);
        CHECK(r.ms >= 1000 && r.ms < 1250);
        CHECK(r.dur >= 980 && r.dur < 1250);
        CHECK(r.level > 1750 && r.level < 3000);     // ffmpeg's sine: 2896 RMS, or 2048 once spread to stereo

        res_t h = play(&m, m.size / 2, 500);         // resume in the middle
        CHECK_EQ(h.end, MP3S_END);
        CHECK(h.frames > 0 && h.frames < r.frames);
        CHECK(h.ms > 800 && h.ms < 1400);

        CHECK_EQ(play(&m, m.size - 300, 900).end, MP3S_END);   // resume in the last moments

        for (int k = 0; k < 12 && (uint32_t)k < m.size / 700; k++) {   // the card fails at any read
            m.fail_after = k;
            CHECK_EQ(play(&m, 0, 0).end, MP3S_IO_ERROR);
        }
        m.fail_after = -1;

        for (uint32_t cut = 0; cut < m.size; cut += 97) {      // cut short anywhere
            mem_t c = m;
            c.size = cut;
            const mp3s_result_t e = play(&c, 0, 0).end;
            CHECK(e == MP3S_END || e == MP3S_BAD);
        }
        srand(7);
        for (int k = 0; k < 150; k++) {              // flipped bytes: must end, must not crash
            mem_t c = m;
            c.data = malloc(m.size);
            memcpy(c.data, m.data, m.size);
            for (int j = 0; j < 40; j++) c.data[(uint32_t)rand() % m.size] = (uint8_t)rand();
            play(&c, 0, 0);
            free(c.data);
        }
        free(m.data);
    }
    mem_t junk = { .data = malloc(600000), .size = 600000, .fail_after = -1 };
    for (uint32_t i = 0; i < junk.size; i++) junk.data[i] = (uint8_t)(rand() >> 7 & 0x7f);
    CHECK_EQ(play(&junk, 0, 0).end, MP3S_BAD);
    CHECK(junk.pos < junk.size);                     // gave up early
    memset(junk.data, 0, junk.size);
    CHECK_EQ(play(&junk, 0, 0).end, MP3S_BAD);
    memcpy(junk.data, "ID3\4\0\0\x7f\x7f\x7f\x7f", 10);        // tag longer than the file
    CHECK_EQ(play(&junk, 0, 0).end, MP3S_BAD);
    junk.size = 0;
    CHECK_EQ(play(&junk, 0, 0).end, MP3S_BAD);
    free(junk.data);
    printf("decoder: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails != 0;
}
