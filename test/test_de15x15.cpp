/* Every wording of every minute must be readable on the 15x15 grid. */

#include "WordClockState.h"

#include "WordClockTypes/ClockType.hpp"

GLOBAL G = {};
uint32_t frontMatrix[MAX_ROW_SIZE] = {0};
uint8_t frontWordId[MAX_ROW_SIZE][MAX_COL_SIZE] = {{WORD_ID_NONE}};

#include "WordClockTypes/DE15x15.hpp"

#include "support/check.h"
#include <set>
#include <stdlib.h>

static std::string lit() {
    std::string text;
    for (uint8_t row = 0; row < 15; row++) {
        for (uint8_t col = 0; col < 15; col++) {
            text += _de15x15.getFrontMatrixPixel(row, col) ? 'x' : '-';
        }
    }
    return text;
}

static std::string show(uint8_t hour, uint8_t minute, uint16_t day,
                        uint8_t vary, uint8_t weekday = 1) {
    memset(frontMatrix, 0, sizeof frontMatrix);
    const TimeFace face = {hour, minute, weekday, day, vary, true};
    _de15x15.showTime(face);
    return lit();
}

int main() {
    size_t wordings = 0;
    for (uint8_t hour = 0; hour < 24; hour++) {
        for (uint8_t minute = 0; minute < 60; minute++) {
            wordings += De15x15_t::wordings(hour, minute).size();
            // Dump for comparison with the generator
            if (getenv("DUMP")) {
                for (const auto &w : De15x15_t::wordings(hour, minute)) {
                    printf("%02d:%02d %s\n", hour, minute, w.c_str());
                }
            }
        }
    }
    check(wordings == 7968, "as many wordings as the generator knows");

    // 60 days of random picks reach every wording, opening and greeting
    std::set<std::string> faces;
    for (uint16_t day = 0; day < 60; day++) {
        for (uint16_t minute = 0; minute < 1440; minute++) {
            faces.insert(show(minute / 60, minute % 60, day, VARY_ALL, day % 7));
        }
    }
    check(_de15x15.complete(), "all sentences fit the grid");
    check(faces.size() > 7968 * 3, "wording and opening vary");

    check(show(9, 17, 1, VARY_ALL) == show(9, 17, 1, VARY_ALL),
          "redrawing a minute changes nothing");
    const std::string before = show(9, 17, 1, VARY_ALL);
    uint8_t ids[sizeof frontWordId];
    memcpy(ids, frontWordId, sizeof ids);
    const uint32_t count = _de15x15.composed();
    memset(frontWordId, WORD_ID_NONE, sizeof frontWordId);
    check(show(9, 17, 1, VARY_ALL) == before &&
              memcmp(ids, frontWordId, sizeof ids) == 0 &&
              _de15x15.composed() == count,
          "a repeated minute comes from the cache, with its word ids");
    check(show(9, 18, 1, VARY_ALL) != before && _de15x15.composed() > count,
          "a new minute is composed");
    check(show(9, 17, 1, 0) == show(9, 17, 2, 0), "without variation: fixed");
    check(show(12, 3, 1, VARY_GREETINGS) != show(12, 3, 1, 0), "Mahlzeit");
    check(show(16, 3, 1, VARY_GREETINGS, 5) != show(16, 3, 1, 0, 5),
          "Feierabend on Friday");
    return report("de15x15");
}
