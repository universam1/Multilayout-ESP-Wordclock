#pragma once

#include "LedFrame.h"
#include "LedStripInterface.h"
#include "NeoMultiFeature.hpp"
#include <Arduino.h>

/*
 * Drives the logical LED chain over several data pins of a classic ESP32, one
 * RMT channel per strand. A task of its own refreshes the strands, which
 * temporal dithering needs even when the face does not change.
 */
class ParallelLedStripAdapter : public LedStripInterface {
private:
    using Strand = NeoPixelBus<NeoMultiFeature, NeoEsp32RmtNWs2812xMethod>;
    static constexpr uint8_t MAX_STRANDS = 8;

    Strand *strands[MAX_STRANDS] = {nullptr};
    uint16_t lengths[MAX_STRANDS] = {0};
    uint8_t strandCount;

    std::vector<uint16_t> drawing; // written by the clock
    std::vector<uint16_t> prepared; // corrected copy of drawing
    std::vector<uint16_t> latched; // handed over by show()
    std::vector<uint16_t> sending; // owned by the refresh task
    uint32_t latchedScale = 65536;
    portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
    volatile bool running = true;
    volatile bool stopped = false;

    void set(uint16_t led, uint16_t r, uint16_t g, uint16_t b) {
        if (led * 3u + 2 < drawing.size()) {
            drawing[led * 3] = r;
            drawing[led * 3 + 1] = g;
            drawing[led * 3 + 2] = b;
        }
    }

    void refresh() {
        uint8_t frame = 0;
        while (running) {
            portENTER_CRITICAL(&lock);
            sending = latched; // same size, so no allocation in here
            const uint32_t scale = latchedScale;
            portEXIT_CRITICAL(&lock);

            const uint8_t bits = G.ledDitherBits;
            const uint16_t ledCount = sending.size() / 3;
            for (uint16_t led = 0; led < ledCount; led++) {
                const StrandPos pos =
                    locateOnStrand(led, lengths, strandCount);
                uint8_t out[3];
                for (uint8_t c = 0; c < 3; c++) {
                    const uint16_t value =
                        (static_cast<uint64_t>(sending[led * 3 + c]) * scale) >>
                        16;
                    out[c] = ditherChannel(value, led, frame, bits);
                }
                strands[pos.strand]->SetPixelColor(
                    pos.index, RgbColor(out[0], out[1], out[2]));
            }
            for (uint8_t s = 0; s < strandCount; s++) {
                strands[s]->Show();
            }
            frame++;
            // Show() sleeps until the strand is free again, so the frame
            // rate is set by the wire. One tick leaves time for the clock.
            vTaskDelay(1);
        }
        stopped = true;
        vTaskDelete(nullptr);
    }

public:
    ParallelLedStripAdapter(uint16_t ledCount, const uint8_t *pins,
                            const uint16_t *strandLengths, uint8_t count)
        : strandCount(count > MAX_STRANDS ? MAX_STRANDS : count),
          drawing(ledCount * 3, 0), prepared(ledCount * 3, 0),
          latched(ledCount * 3, 0),
          sending(ledCount * 3, 0) {
        uint16_t remaining = ledCount;
        for (uint8_t s = 0; s < strandCount; s++) {
            const bool last = s + 1 == strandCount;
            lengths[s] = (last || strandLengths[s] > remaining)
                             ? remaining
                             : strandLengths[s];
            remaining -= lengths[s];
            strands[s] = new Strand(lengths[s] > 0 ? lengths[s] : 1, pins[s],
                                    static_cast<NeoBusChannel>(s));
            strands[s]->Begin();
        }
        xTaskCreatePinnedToCore(
            [](void *self) {
                static_cast<ParallelLedStripAdapter *>(self)->refresh();
            },
            "ledRefresh", 4096, this, 2, nullptr, 1);
    }

    ~ParallelLedStripAdapter() override {
        running = false;
        while (!stopped) {
            delay(1);
        }
        for (uint8_t s = 0; s < strandCount; s++) {
            delete strands[s];
        }
    }

    void setRgbPixel(uint16_t index, HsbColor color) override {
        uint16_t r, g, b;
        hsbTo88(color.H, color.S, color.B, r, g, b);
        set(index, r, g, b);
    }

    void setRgbwPixel(uint16_t index, RgbwColor color) override {
        set(index, color.R << 8, color.G << 8, color.B << 8);
    }

    void clearPixel(uint16_t index) override { set(index, 0, 0, 0); }

    void show() override {
        prepared = drawing;
        if (G.ledGamma) {
            applyLightness(prepared);
        }
        const uint32_t scale = currentLimitScale(prepared, G.ledMaxMilliamps);
        portENTER_CRITICAL(&lock);
        latched = prepared;
        latchedScale = scale;
        portEXIT_CRITICAL(&lock);
    }
};
