#include "mp3stream.h"
#include "mp3info.h"
#include <string.h>

_Static_assert(sizeof(mp3d_sample_t) == sizeof(int16_t), "minimp3 must be built for 16-bit output");

// Reads whole sectors to a 4-byte boundary where it can: the SD driver then moves the
// data straight into buf by DMA, instead of one sector at a time through a spare buffer.
static bool fill(mp3s_t *s)
{
    const size_t rest = s->have - s->at, pad = (0 - rest) & 3;
    memmove(s->buf + pad, s->buf + s->at, rest);
    s->at = pad;
    s->have = pad + rest;
    while (!s->eof) {
        const size_t room = MP3S_BUF - s->have, odd = (s->file_pos + room) % 512;
        if (room <= odd) break;
        const int n = s->io.read(s->io.ctx, s->buf + s->have, room - odd);
        if (n < 0) return false;
        if (n == 0) s->eof = true;
        s->have += (size_t)n;
        s->file_pos += (uint32_t)n;
    }
    return true;
}

static bool jump(mp3s_t *s, uint32_t off)
{
    s->have = s->at = 0;
    s->eof = false;
    s->file_pos = off;
    return s->io.seek(s->io.ctx, off);
}

mp3s_result_t mp3s_open(mp3s_t *s, const mp3s_io_t *io, uint32_t start, uint32_t start_ms)
{
    memset(s, 0, sizeof(*s));
    s->io = *io;
    mp3dec_init(&s->dec);
    if (!jump(s, 0) || !fill(s)) return MP3S_IO_ERROR;

    uint32_t audio = 0;
    for (int tags = 0; tags < 4; tags++) {          // some taggers stack several
        const uint32_t n = mp3_id3v2_size(s->buf, s->have);
        if (!n) break;
        audio += n;
        if (audio >= io->size) return MP3S_BAD;
        if (!jump(s, audio) || !fill(s)) return MP3S_IO_ERROR;
    }
    const int f = mp3_find_frame(s->buf, s->have);
    if (f >= 0) s->duration_ms = mp3_duration_ms(s->buf + f, s->have - (size_t)f, io->size - audio - (uint32_t)f);

    if (start > audio && start < io->size) {
        if (!jump(s, start) || !fill(s)) return MP3S_IO_ERROR;
        s->pos_us = (uint64_t)start_ms * 1000;
        s->any = true;                              // it played before: nothing left means the end, not a bad file
    }
    return MP3S_FRAME;
}

mp3s_result_t mp3s_next(mp3s_t *s, int16_t *pcm, int *frames, uint32_t *hz)
{
    for (;;) {
        // The decoder checks the following frame's header, so keep two full frames buffered.
        if (!s->eof && s->have - s->at < MP3S_BUF / 2 && !fill(s)) return MP3S_IO_ERROR;
        const size_t left = s->have - s->at;
        if (left < 4) return s->any ? MP3S_END : MP3S_BAD;

        mp3dec_frame_info_t info = { 0 };
        const int n = mp3dec_decode_frame(&s->dec, s->buf + s->at, (int)left, pcm, &info);
        if (info.frame_bytes <= 0) {                // needs more data than there is
            if (s->eof) return s->any ? MP3S_END : MP3S_BAD;
            if (!fill(s)) return MP3S_IO_ERROR;
            if (s->have - s->at == left && !s->eof) s->at++;      // full and still nothing: move on
            continue;
        }
        s->at += (size_t)info.frame_bytes < left ? (size_t)info.frame_bytes : left;
        if (n <= 0 || info.hz <= 0) {
            s->junk += (uint32_t)info.frame_bytes;
            if (s->junk > MP3S_MAX_JUNK) return MP3S_BAD;
            continue;
        }
        s->junk = 0;
        s->any = true;
        if (info.channels == 1)
            for (int i = n - 1; i >= 0; i--) pcm[2 * i] = pcm[2 * i + 1] = pcm[i];
        s->pos_us += (uint64_t)n * 1000000 / (uint32_t)info.hz;
        *frames = n;
        *hz = (uint32_t)info.hz;
        return MP3S_FRAME;
    }
}

uint32_t mp3s_offset(const mp3s_t *s) { return s->file_pos - (uint32_t)(s->have - s->at); }
uint32_t mp3s_ms(const mp3s_t *s) { return (uint32_t)(s->pos_us / 1000); }
