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
 * Output value of one channel in one frame of a pattern of 2^bits frames,
 * bits being 0 (off) to 3. The two LEDs of a letter are neighbours on the chain
 * and use complementary thresholds, so one is brighter while the other is
 * darker. Neighbouring letters are shifted against each other.
 */
inline uint8_t ditherChannel(uint16_t value88, uint16_t led, uint8_t frame,
                             uint8_t bits) {
    static const uint8_t SEQUENCE[8] = {0, 4, 2, 6, 1, 5, 3, 7};
    const uint8_t drop = 8 - bits;
    const uint32_t steps = 1u << bits;
    const uint32_t value = (value88 + (1u << (drop - 1))) >> drop;
    // The first 2^bits entries of SEQUENCE, scaled down, are the shorter order.
    uint32_t threshold = SEQUENCE[(frame + (led >> 1)) & (steps - 1)] >> (3 - bits);
    if (led & 1) {
        threshold = steps - 1 - threshold;
    }
    const uint32_t out =
        (value >> bits) + ((value & (steps - 1)) > threshold ? 1 : 0);
    return out > 255 ? 255 : out;
}

/*
 * CIE 1931 lightness: makes equal steps of the brightness setting look equal.
 * It is applied to the brightest channel of each LED and the others follow, so
 * the colour stays as chosen. A lit LED never drops below one 3 bit step.
 */
inline void applyLightness(std::vector<uint16_t> &frame) {
    for (size_t i = 0; i + 2 < frame.size(); i += 3) {
        uint16_t max = frame[i];
        max = frame[i + 1] > max ? frame[i + 1] : max;
        max = frame[i + 2] > max ? frame[i + 2] : max;
        if (max == 0) {
            continue;
        }
        const float lightness = max * 100.f / 65280.f;
        const float root = (lightness + 16.f) / 116.f;
        const float luminance = lightness <= 8.f ? lightness / 903.3f
                                                 : root * root * root;
        float target = luminance * 65280.f;
        target = target < 32.f ? 32.f : target;
        for (size_t c = i; c < i + 3; c++) {
            frame[c] = static_cast<uint16_t>(frame[c] * target / max + 0.5f);
        }
    }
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
