// Just enough MP3 parsing to skip tags and work out the length. Pure logic.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Bytes taken by an ID3v2 tag at the start of buf (10 bytes needed), else 0.
uint32_t mp3_id3v2_size(const uint8_t *buf, size_t len);

typedef struct {
    uint32_t hz;
    uint16_t kbps;
    uint16_t samples;       // per frame
    uint16_t bytes;         // frame length
    uint8_t channels;
} mp3_frame_t;

bool mp3_parse_frame(const uint8_t h[4], mp3_frame_t *f);   // Layer III only

// Length in ms from the first frame: Xing/Info or VBRI count if there is one,
// otherwise assumes a constant bit rate. audio_bytes is the file from this frame on.
uint32_t mp3_duration_ms(const uint8_t *frame, size_t len, uint32_t audio_bytes);

// First offset in buf where two frames in a row parse, or -1.
int mp3_find_frame(const uint8_t *buf, size_t len);
