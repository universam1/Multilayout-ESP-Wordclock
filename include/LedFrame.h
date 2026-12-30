#pragma once

#include <stdint.h>
#include <vector>

/*
 * Hardware independent part of the parallel strand output: an 8.8 fixed point
 * frame buffer, temporal dithering, a current limiter and the split of the
 * logical LED chain into strands.
 */

struct StrandPos {
    uint8_t strand;
    uint16_t index;
};

/* The last strand takes whatever exceeds the configured lengths. */
inline StrandPos locateOnStrand(uint16_t led, const uint16_t *lengths,
                                uint8_t strands) {
    uint8_t s = 0;
    while (s + 1 < strands && led >= lengths[s]) {
        led -= lengths[s];
        s++;
    }
    return {s, led};
}

inline void hsbTo88(float h, float s, float b, uint16_t &r, uint16_t &g,
                    uint16_t &bl) {
    float rgb[3] = {b, b, b};
    if (s > 0.f) {
        h = (h >= 1.f ? h - 1.f : h) * 6.f;
        const int sector = static_cast<int>(h);
        const float f = h - sector;
        const float p = b * (1.f - s);
        const float q = b * (1.f - s * f);
        const float t = b * (1.f - s * (1.f - f));
        const float table[6][3] = {{b, t, p}, {q, b, p}, {p, b, t},
                                   {p, q, b}, {t, p, b}, {b, p, q}};
        for (uint8_t i = 0; i < 3; i++) {
            rgb[i] = table[sector % 6][i];
        }
    }
    r = static_cast<uint16_t>(rgb[0] * 255.f * 256.f + 0.5f);
    g = static_cast<uint16_t>(rgb[1] * 255.f * 256.f + 0.5f);
    bl = static_cast<uint16_t>(rgb[2] * 255.f * 256.f + 0.5f);
}

/*
 * Output value of one channel in one of four frames (+2 bit). The two LEDs of
 * a letter are neighbours on the chain and use complementary thresholds, so
 * one is brighter while the other is darker. Neighbouring letters are shifted
 * against each other.
 */
inline uint8_t ditherChannel(uint16_t value88, uint16_t led, uint8_t frame,
                             bool dither) {
    if (!dither) {
        const uint32_t rounded = (value88 + 128u) >> 8;
        return rounded > 255 ? 255 : rounded;
    }
    static const uint8_t SEQUENCE[4] = {0, 2, 1, 3};
    const uint16_t value82 = (value88 + 32u) >> 6;
    uint8_t threshold = SEQUENCE[(frame + (led >> 1)) & 3];
    if (led & 1) {
        threshold = 3 - threshold;
    }
    const uint16_t out = (value82 >> 2) + ((value82 & 3) > threshold ? 1 : 0);
    return out > 255 ? 255 : out;
}

/*
 * Scale factor (65536 = 1.0) that keeps the estimated current of a WS2812B
 * frame below the limit: 20 mA per channel at full scale, 1 mA idle per LED.
 */
inline uint32_t currentLimitScale(const std::vector<uint16_t> &frame,
                                  uint32_t maxMilliamps) {
    uint64_t sum = 0;
    for (const uint16_t value : frame) {
        sum += value;
    }
    const uint32_t idle = frame.size() / 3;
    const uint64_t active = sum * 20 / (255u * 256u);
    if (maxMilliamps == 0 || idle + active <= maxMilliamps) {
        return 65536;
    }
    if (maxMilliamps <= idle) {
        return 0;
    }
    return static_cast<uint32_t>(((maxMilliamps - idle) * 65536ull) / active);
}
