#include "resample.h"
#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

void rs_init(resampler_t *r, uint32_t in_rate, uint32_t out_rate)
{
    memset(r, 0, sizeof(*r));
    r->in_rate = in_rate;
    r->out_rate = out_rate;
    r->fill = 1;
    // Cut off just below the lower of the two Nyquist limits (fraction of the input rate).
    const float fc = 0.46f * (out_rate < in_rate ? (float)out_rate / (float)in_rate : 1.0f);
    for (int p = 0; p <= RS_PHASES; p++) {
        float sum = 0;
        for (int t = 0; t < RS_TAPS; t++) {
            // Distance, in input samples, from the output instant to tap t (oldest first).
            const float x = (float)(t - (RS_TAPS / 2 - 1)) - (float)p / RS_PHASES;
            const float w = x / (RS_TAPS / 2);
            const float win = fabsf(w) >= 1 ? 0 : 0.42f + 0.5f * cosf(PI_F * w) + 0.08f * cosf(2 * PI_F * w);
            const float s = fabsf(x) < 1e-6f ? 2 * fc : sinf(2 * PI_F * fc * x) / (PI_F * x);
            sum += r->coef[p][t] = s * win;
        }
        for (int t = 0; t < RS_TAPS; t++) r->coef[p][t] /= sum;    // unity gain at DC
    }
}

static int16_t clip(float v)
{
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)(v + (v >= 0 ? 0.5f : -0.5f));
}

size_t rs_process(resampler_t *r, const int16_t *in, size_t in_frames, size_t *used,
                  int16_t *out, size_t out_frames)
{
    size_t i = 0, o = 0;
    for (;;) {
        while (r->fill > 0 && i < in_frames) {
            // Each sample is stored twice so that the filter always reads a straight run.
            for (int c = 0; c < 2; c++) r->hist[c][r->pos] = r->hist[c][r->pos + RS_TAPS] = in[2 * i + c];
            r->pos = (r->pos + 1) % RS_TAPS;
            r->fill--;
            i++;
        }
        if (r->fill > 0 || o >= out_frames) break;

        const float ph = (float)r->acc * RS_PHASES / (float)r->out_rate;
        int p = (int)ph;
        if (p >= RS_PHASES) p = RS_PHASES - 1;
        const float f = ph - (float)p;
        const float *c0 = r->coef[p], *c1 = r->coef[p + 1];
        const float *l = &r->hist[0][r->pos], *q = &r->hist[1][r->pos];
        float a = 0, b = 0;
        for (int t = 0; t < RS_TAPS; t++) {
            const float k = c0[t] + f * (c1[t] - c0[t]);
            a += k * l[t];
            b += k * q[t];
        }
        out[2 * o] = clip(a);
        out[2 * o + 1] = clip(b);
        o++;

        r->acc += r->in_rate;
        while (r->acc >= r->out_rate) {
            r->acc -= r->out_rate;
            r->fill++;
        }
    }
    *used = i;
    return o;
}
