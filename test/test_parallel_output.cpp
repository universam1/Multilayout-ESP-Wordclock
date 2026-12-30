/* The strand split, the dithering and the current limit. */

#include "LedFrame.h"
#include "support/check.h"

int main() {
    const uint16_t lengths[3] = {60, 60, 30};
    check(locateOnStrand(59, lengths, 3).strand == 0, "end of first strand");
    check(locateOnStrand(60, lengths, 3).strand == 1, "start of second");
    check(locateOnStrand(60, lengths, 3).index == 0, "index restarts");
    check(locateOnStrand(155, lengths, 3).index == 35, "last takes the rest");

    for (uint8_t bits = 1; bits <= 3; bits++) {
        const uint8_t frames = 1 << bits;
        bool means = true;
        bool pairsSteady = true;
        for (uint32_t value = 0; value < 255 * 256; value += 256 / frames) {
            for (uint16_t led = 0; led < 16; led += 2) {
                uint32_t sum = 0;
                uint32_t low = 1000, high = 0;
                for (uint8_t f = 0; f < frames; f++) {
                    const uint32_t pair =
                        ditherChannel(value, led, f, bits) +
                        ditherChannel(value, led + 1, f, bits);
                    sum += pair;
                    low = pair < low ? pair : low;
                    high = pair > high ? pair : high;
                }
                means = means && sum * 128 == value * frames; // 8.8 fixed point
                pairsSteady = pairsSteady && high - low <= 1;
            }
        }
        check(means, "the pattern averages to the requested value");
        check(pairsSteady, "the two LEDs of a letter dither in antiphase");
    }
    check(ditherChannel(384, 0, 0, 0) == 2, "without dithering it rounds");

    std::vector<uint16_t> frame(450 * 3, 255 * 256);
    const uint32_t scale = currentLimitScale(frame, 4500);
    const uint64_t current = 450 + 450ull * 60 * scale / 65536;
    check(current <= 4500 && current > 4400, "full white is limited");
    frame.assign(450 * 3, 256);
    check(currentLimitScale(frame, 4500) == 65536, "dim frames stay as is");

    std::vector<uint16_t> pixel = {65280, 32640, 0};
    applyLightness(pixel);
    check(pixel[0] == 65280 && pixel[1] == 32640, "full scale is unchanged");
    pixel = {32640, 16320, 0};
    applyLightness(pixel);
    check(pixel[0] > 11900 && pixel[0] < 12100, "50 % lightness is 18 % light");
    check(pixel[1] * 2 >= pixel[0] - 1 && pixel[1] * 2 <= pixel[0] + 1,
          "the colour keeps its ratios");

    bool distinct = true;
    for (int percent = 1; percent <= 100; percent++) {
        pixel = {static_cast<uint16_t>(percent * 65280 / 100), 0, 0};
        applyLightness(pixel);
        uint32_t eighths = 0;
        for (uint8_t f = 0; f < 8; f++) {
            eighths += ditherChannel(pixel[0], 0, f, 3);
        }
        const uint32_t step = (pixel[0] + 16) >> 5;
        distinct = distinct && step > 0 && eighths == (step > 2040 ? 2040 : step);
    }
    check(distinct, "every percent step is lit and reaches the LEDs");

    return report("parallel output");
}
