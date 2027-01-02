#include "mp3info.h"
#include <string.h>

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

uint32_t mp3_id3v2_size(const uint8_t *b, size_t len)
{
    if (len < 10 || memcmp(b, "ID3", 3) || b[3] == 0xff || b[4] == 0xff) return 0;
    if ((b[6] | b[7] | b[8] | b[9]) & 0x80) return 0;          // sizes are 7 bits per byte
    const uint32_t n = (uint32_t)b[6] << 21 | (uint32_t)b[7] << 14 | (uint32_t)b[8] << 7 | b[9];
    return 10 + n + (b[5] & 0x10 ? 10 : 0);                    // footer
}

bool mp3_parse_frame(const uint8_t h[4], mp3_frame_t *f)
{
    static const uint16_t br1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
    static const uint16_t br2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
    static const uint16_t sr[3] = { 44100, 48000, 32000 };
    if (h[0] != 0xff || (h[1] & 0xe0) != 0xe0) return false;
    const int ver = h[1] >> 3 & 3, layer = h[1] >> 1 & 3, bi = h[2] >> 4, si = h[2] >> 2 & 3;
    if (ver == 1 || layer != 1 || bi == 0 || bi == 15 || si == 3) return false;
    const bool v1 = ver == 3;
    f->hz = sr[si] >> (v1 ? 0 : ver == 2 ? 1 : 2);
    f->kbps = v1 ? br1[bi] : br2[bi];
    f->samples = v1 ? 1152 : 576;
    f->bytes = (uint16_t)(f->samples / 8u * f->kbps * 1000u / f->hz + (h[2] >> 1 & 1));
    f->channels = (h[3] >> 6) == 3 ? 1 : 2;
    return true;
}

uint32_t mp3_duration_ms(const uint8_t *p, size_t len, uint32_t audio_bytes)
{
    mp3_frame_t f;
    if (len < 4 || !mp3_parse_frame(p, &f)) return 0;
    const size_t side = f.samples == 1152 ? (f.channels == 1 ? 17 : 32) : (f.channels == 1 ? 9 : 17);
    uint32_t frames = 0;
    const size_t x = 4 + side;
    if (len >= x + 12 && (!memcmp(p + x, "Xing", 4) || !memcmp(p + x, "Info", 4)) && (p[x + 7] & 1))
        frames = be32(p + x + 8);
    else if (len >= 36 + 18 && !memcmp(p + 36, "VBRI", 4))
        frames = be32(p + 36 + 14);
    if (frames) return (uint32_t)((uint64_t)frames * f.samples * 1000 / f.hz);
    return (uint32_t)((uint64_t)audio_bytes * 8 / f.kbps);
}

int mp3_find_frame(const uint8_t *b, size_t len)
{
    for (size_t i = 0; i + 4 <= len; i++) {
        mp3_frame_t f, g;
        if (!mp3_parse_frame(b + i, &f)) continue;
        if (i + f.bytes + 4 > len) continue;
        if (mp3_parse_frame(b + i + f.bytes, &g) && g.hz == f.hz) return (int)i;
    }
    return -1;
}
