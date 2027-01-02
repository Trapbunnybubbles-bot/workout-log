// Stereo 16-bit sample-rate converter: 16-tap windowed sinc, 32 phases with
// linear interpolation between them. Exact rational stepping, so no drift.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define RS_TAPS   16
#define RS_PHASES 32

typedef struct {
    uint32_t in_rate, out_rate, acc;
    int fill;                                   // input frames still needed before the next output
    int pos;
    float hist[2][RS_TAPS * 2];
    float coef[RS_PHASES + 1][RS_TAPS];
} resampler_t;

void rs_init(resampler_t *r, uint32_t in_rate, uint32_t out_rate);
// Returns frames written; *used is the number of input frames consumed.
size_t rs_process(resampler_t *r, const int16_t *in, size_t in_frames, size_t *used,
                  int16_t *out, size_t out_frames);
