#include "volume.h"

int vol_clamp(int v) { return v < 0 ? 0 : v > VOL_MAX ? VOL_MAX : v; }

int vol_half_db(int v)
{
    v = vol_clamp(v);
    return v == 0 ? -1 : (VOL_MAX - v) * 3;
}

int vol_to_avrcp(int v) { return (vol_clamp(v) * 127 + VOL_MAX / 2) / VOL_MAX; }
int vol_from_avrcp(int a) { return vol_clamp((a * VOL_MAX + 63) / 127); }

int32_t vol_gain_q15(int v)
{
    const int h = vol_half_db(v);
    if (h < 0) return 0;
    int64_t g = 32768;
    for (int i = 0; i < h; i++) g = g * 30935 >> 15;    // 10^(-0.5/20) = 0.94406
    return (int32_t)g;
}

void vol_apply(int16_t *pcm, size_t frames, int32_t *gain, int32_t target)
{
    int32_t g = *gain;
    for (size_t i = 0; i < frames; i++) {
        const int32_t d = target - g;
        g += d > 32 ? 32 : d < -32 ? -32 : d;           // full scale in about 23 ms
        pcm[2 * i] = (int16_t)((pcm[2 * i] * (int64_t)g) >> 15);
        pcm[2 * i + 1] = (int16_t)((pcm[2 * i + 1] * (int64_t)g) >> 15);
    }
    *gain = g;
}
