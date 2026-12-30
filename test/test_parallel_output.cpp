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

    return report("parallel output");
}
