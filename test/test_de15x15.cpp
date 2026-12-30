/* Every minute of the 15x15 layout must be readable on the grid. */

#include "WordClockState.h"

#include "WordClockTypes/ClockType.hpp"

GLOBAL G = {};
uint32_t frontMatrix[MAX_ROW_SIZE] = {0};
uint8_t frontWordId[MAX_ROW_SIZE][MAX_COL_SIZE] = {{WORD_ID_NONE}};

#include "WordClockTypes/DE15x15.hpp"

#include "support/check.h"
#include <string>

static std::string sentence(uint8_t hour, uint8_t minute) {
    memset(frontMatrix, 0, sizeof frontMatrix);
    _de15x15.showTime(hour, minute, true);
    std::string text;
    for (uint8_t row = 0; row < 15; row++) {
        for (uint8_t col = 0; col < 15; col++) {
            text += _de15x15.getFrontMatrixPixel(row, col) ? 'x' : '-';
        }
    }
    return text;
}

int main() {
    std::string previous;
    bool distinct = true;
    for (uint8_t hour = 0; hour < 12; hour++) {
        for (uint8_t minute = 0; minute < 60; minute++) {
            const std::string now = sentence(hour, minute);
            distinct = distinct && now != previous;
            previous = now;
        }
    }
    check(_de15x15.complete(), "all 720 sentences fit the grid");
    check(distinct, "every minute changes the face");
    return report("de15x15");
}
