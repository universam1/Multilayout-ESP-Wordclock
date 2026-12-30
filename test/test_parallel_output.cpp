/* The strand split, the dithering and the current limit. */

#include "LedFrame.h"
#include "support/check.h"

int main() {
    const uint16_t lengths[3] = {60, 60, 30};
    check(locateOnStrand(59, lengths, 3).strand == 0, "end of first strand");
    check(locateOnStrand(60, lengths, 3).strand == 1, "start of second");
    check(locateOnStrand(60, lengths, 3).index == 0, "index restarts");
    check(locateOnStrand(155, lengths, 3).index == 35, "last takes the rest");

    bool means = true;
    bool pairsSteady = true;
    for (uint32_t value = 0; value < 255 * 256; value += 64) {
        for (uint16_t led = 0; led < 8; led += 2) {
            uint32_t sum = 0;
            uint32_t low = 1000, high = 0;
            for (uint8_t frame = 0; frame < 4; frame++) {
                const uint32_t pair = ditherChannel(value, led, frame, true) +
                                      ditherChannel(value, led + 1, frame, true);
                sum += pair;
                low = pair < low ? pair : low;
                high = pair > high ? pair : high;
            }
            means = means && sum * 32 == value; // 8 samples, 8.8 fixed point
            pairsSteady = pairsSteady && high - low <= 1;
        }
    }
    check(means, "four frames average to the requested value");
    check(pairsSteady, "the two LEDs of a letter dither in antiphase");

    std::vector<uint16_t> frame(450 * 3, 255 * 256);
    const uint32_t scale = currentLimitScale(frame, 4500);
    const uint64_t current = 450 + 450ull * 60 * scale / 65536;
    check(current <= 4500 && current > 4400, "full white is limited");
    frame.assign(450 * 3, 256);
    check(currentLimitScale(frame, 4500) == 65536, "dim frames stay as is");

    return report("parallel output");
}
