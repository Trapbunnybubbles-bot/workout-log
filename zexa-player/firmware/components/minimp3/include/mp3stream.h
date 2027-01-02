// Reads an MP3 through callbacks and hands out one decoded frame at a time.
// No hardware or file-system calls, so the host tests cover it.
//
// mp3s_next() needs about 17 KB of stack: minimp3 keeps its working memory there.
#pragma once
#include "minimp3.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MP3S_BUF      8192          // holds several of the largest frames (1441 bytes)
#define MP3S_MAX_JUNK (256 * 1024)  // this much without a decodable frame: give the file up

typedef struct {
    int (*read)(void *ctx, void *buf, size_t n);     // bytes read, 0 at the end, < 0 on error
    bool (*seek)(void *ctx, uint32_t offset);
    void *ctx;
    uint32_t size;
} mp3s_io_t;

typedef enum {
    MP3S_FRAME,      // pcm holds frames
    MP3S_END,        // finished normally
    MP3S_BAD,        // not playable
    MP3S_IO_ERROR,   // the card failed, not the file
} mp3s_result_t;

typedef struct {
    mp3s_io_t io;
    mp3dec_t dec;
    _Alignas(4) uint8_t buf[MP3S_BUF];
    size_t have, at;
    uint32_t file_pos;          // file offset of buf[have]
    uint32_t junk;
    bool eof, any;
    uint32_t duration_ms;
    uint64_t pos_us;            // playing time up to the end of the last frame
} mp3s_t;

// start_offset and start_ms resume inside a file; 0, 0 plays from the top.
mp3s_result_t mp3s_open(mp3s_t *s, const mp3s_io_t *io, uint32_t start_offset, uint32_t start_ms);
// pcm: room for MINIMP3_MAX_SAMPLES_PER_FRAME samples. Output is always stereo.
mp3s_result_t mp3s_next(mp3s_t *s, int16_t *pcm, int *frames, uint32_t *hz);
uint32_t mp3s_offset(const mp3s_t *s);   // pass to mp3s_open to resume here
uint32_t mp3s_ms(const mp3s_t *s);
