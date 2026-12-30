#pragma once

#include "ClockType.hpp"
#include <string>
#include <vector>

/*
 * Southern German, 24 hours, every minute in words and in every way of saying
 * it. Vocabulary (src/vocab.rs) and grid come from
 * universam1/wortuhr-generator:
 * `generate --extras --stunden beide`. In the strings below o, u and s stand
 * for Ö, Ü and ẞ, and '+' joins parts that need no dark cell between them.
 *
 * Words are not listed with coordinates: a sentence is read left to right and
 * top to bottom, each part at its first occurrence after the previous one,
 * with a dark cell between words that share a row.
 *
 * Which wording, opening and colour a minute gets is derived from the date and
 * time alone, so drawing the same minute again changes nothing.
 */

class De15x15_t : public ClockType {
public:
    static constexpr uint8_t OPENINGS = 5;

    virtual LanguageAbbreviation usedLang() override {
        return LanguageAbbreviation::DE;
    };

    virtual uint8_t rowsWordMatrix() override { return 15; };
    virtual uint8_t colsWordMatrix() override { return 15; };
    virtual bool hasDreiviertel() override { return true; }
    virtual bool hasLed4x() override { return false; }
    virtual bool hasVariation() override { return true; }

    static const char *opening(uint8_t index) {
        static const char *const LIST[OPENINGS] = {
            "ES IST", "ES ISCH", "S ISCH", "JETZT ISCH", "WIR HABEN JETZT"};
        return LIST[index % OPENINGS];
    }

    /* Every way to say a time, without opening; the first is the standard. */
    static std::vector<std::string> wordings(uint8_t hour, uint8_t minute) {
        const std::string h = hourName(hour % 12);
        const std::string n = hourName((hour + 1) % 12);
        const std::string quarter = "VIER+TEL";
        std::vector<std::string> out;

        std::vector<std::string> uhr;
        uhr.push_back((hour % 12 == 1 ? std::string("EIN") : h) + " UHR");
        std::string full = hour == 0 ? std::string("NULL") : number(hour);
        if (full == "EINS") {
            full = "EIN";
        }
        if (full + " UHR" != uhr[0]) {
            uhr.push_back(full + " UHR");
        }

        /* "fünf nach drei" and "fünf Minuten nach drei" */
        auto relative = [&](uint8_t diff, bool after,
                            const std::string &target) {
            const std::string to = (after ? " NACH " : " VOR ") + target;
            out.push_back(number(diff) + to);
            out.push_back((diff == 1 ? std::string("EINE MINUTE")
                                     : number(diff) + " MINUTEN") +
                          to);
        };
        /* up to 10 minutes before or after quarter, half, three quarters */
        auto around = [&](uint8_t anchor, const std::string &target) {
            const int diff = static_cast<int>(minute) - anchor;
            if (diff != 0 && diff >= -10 && diff <= 10) {
                relative(diff > 0 ? diff : -diff, diff > 0, target);
            }
        };

        if (minute == 15) {
            out.push_back(quarter + " " + n);
            out.push_back(quarter + " NACH " + h);
        }
        if (minute == 30) {
            out.push_back("HALB " + n);
        }
        if (minute == 45) {
            out.push_back("DREI+" + quarter + " " + n);
            out.push_back(quarter + " VOR " + n);
        }
        if (minute == 0) {
            out.insert(out.end(), uhr.begin(), uhr.end());
            out.push_back("PUNKT " + h);
        } else {
            around(30, "HALB " + n);
            if (minute < 30) {
                relative(minute, true, h);
            }
            if (minute > 30) {
                relative(60 - minute, false, n);
            }
            around(15, quarter + " " + n);
            around(45, "DREI+" + quarter + " " + n);
            for (const std::string &u : uhr) {
                out.push_back(u + " " + number(minute));
            }
        }
        return out;
    }

    /*
     * ClockWork asks on every pass of the main loop. Composing the sentence
     * allocates and searches the grid, so it is done once per change and the
     * result copied back otherwise.
     */
    bool showTime(const TimeFace &time) override {
        const uint32_t key[2] = {
            static_cast<uint32_t>((time.dayOfYear * 1440UL) + time.hour * 60UL +
                                  time.minute),
            static_cast<uint32_t>(time.weekday | (time.vary << 8) |
                                  (time.itIs << 16))};
        if (cached && key[0] == cachedKey[0] && key[1] == cachedKey[1]) {
            memcpy(frontMatrix, cachedMatrix, sizeof cachedMatrix);
            memcpy(frontWordId, cachedWordId, sizeof cachedWordId);
            return true;
        }
        compose(time);
        cached = true;
        cachedKey[0] = key[0];
        cachedKey[1] = key[1];
        memcpy(cachedMatrix, frontMatrix, sizeof cachedMatrix);
        memcpy(cachedWordId, frontWordId, sizeof cachedWordId);
        compositions++;
        return true;
    }

    /* How often a sentence was composed; for the tests. */
    uint32_t composed() const { return compositions; }

private:
    bool cached = false;
    uint32_t cachedKey[2] = {0, 0};
    uint32_t cachedMatrix[15] = {0};
    uint8_t cachedWordId[15][MAX_COL_SIZE] = {{0}};
    uint32_t compositions = 0;

    void compose(const TimeFace &time) {
        const std::vector<std::string> list = wordings(time.hour, time.minute);
        uint32_t seed =
            (time.dayOfYear * 1440UL) + time.hour * 60UL + time.minute;

        const uint8_t form = draw(seed) % list.size();
        const uint8_t start = draw(seed) % OPENINGS;
        colorIndex = draw(seed) % 5;

        Cursor at;
        uint8_t id = static_cast<uint8_t>(FrontWord::min_1);
        place(at, id, opening((time.vary & VARY_OPENING) ? start : 0),
              time.itIs);
        place(at, id, list[(time.vary & VARY_WORDING) ? form : 0].c_str(), true);

        if (time.vary & VARY_GREETINGS) {
            if (time.weekday == 5 && time.hour >= 16) {
                Cursor greeting;
                place(greeting, id, "FEIERABEND", true);
            }
            if (time.hour == 12) {
                Cursor greeting;
                place(greeting, id, "MAHLZEIT", true);
            }
        }
    }

public:
    /* The light colour of the minute drawn last, as HSB hue and saturation. */
    void variedColor(float &hue, float &saturation) override {
        // warm white, white, amber, green, blue
        static const float HUE[5] = {36, 0, 34, 136, 206};
        static const float SATURATION[5] = {0.37f, 0.f, 0.75f, 0.51f, 0.50f};
        hue = HUE[colorIndex] / 360.f;
        saturation = SATURATION[colorIndex];
    }

    /* Single words, used by the countdown and the boot sequence. */
    void drawWord(FrontWord word) override {
        const uint8_t index = static_cast<uint8_t>(word);
        const uint8_t hour0 = static_cast<uint8_t>(FrontWord::hour_0);
        std::string text;

        if (word == FrontWord::es_ist) {
            text = "ES IST";
        } else if (word == FrontWord::eins) {
            text = "EINS";
        } else if (word == FrontWord::uhr) {
            text = "UHR";
        } else if (index > hour0 && index <= hour0 + 12) {
            text = hourName((index - hour0) % 12);
        } else if (word == FrontWord::min_5) {
            text = "FuNF";
        } else if (word == FrontWord::min_10) {
            text = "ZEHN";
        }
        Cursor at;
        uint8_t id = index;
        // show() has set the id already, so keep it for every part
        place(at, id, text.c_str(), true, false);
    }

    /* False after a part could not be placed; for the tests. */
    bool complete() const { return placedAll; }

private:
    struct Cursor {
        uint8_t row = 0;
        uint8_t col = 0;
        bool first = true;
    };

    bool placedAll = true;
    uint8_t colorIndex = 0;

    static uint32_t draw(uint32_t &seed) {
        seed += 0x6D2B79F5UL;
        uint32_t t = (seed ^ (seed >> 15)) * (seed | 1UL);
        t ^= t + (t ^ (t >> 7)) * (t | 61UL);
        return t ^ (t >> 14);
    }

    static const char *line(uint8_t row) {
        static const char *const GRID[15] = {
            "WIRESHABENIST..", "JETZT.ISCH.VIER", "ACHTELFDREINEUN",
            "ZWEINSECHSIEBEN", "ZWoLFuNFZEHNULL", "UNDZWANZIGPUNKT",
            "MINUTEN.NACHVOR", "UHRHALBDREIVIER", "TEL.ELFNEUNACHT",
            "DREINSECHSIEBEN", "FuNFVIERZWEIUND", "DREIsIGZWoLFuNF",
            "VIERZWANZIGZEHN", "FEIERABENDPROST", "MAHLZEITSERVUS."};
        return GRID[row];
    }

    static std::string hourName(uint8_t hour) {
        static const char *const LIST[12] = {
            "ZWoLF", "EINS",   "ZWEI", "DREI", "VIER", "FuNF",
            "SECHS", "SIEBEN", "ACHT", "NEUN", "ZEHN", "ELF"};
        return LIST[hour % 12];
    }

    /* 1 to 59 */
    static std::string number(uint8_t value) {
        static const char *const TEENS[7] = {"DREI", "VIER", "FuNF", "SECH",
                                             "SIEB", "ACHT", "NEUN"};
        static const char *const TENS[4] = {"ZWANZIG", "DREI+sIG", "VIER+ZIG",
                                            "FuNF+ZIG"};
        if (value <= 12) {
            return hourName(value % 12);
        }
        if (value < 20) {
            return std::string(TEENS[value - 13]) + "+ZEHN";
        }
        const std::string tens = TENS[value / 10 - 2];
        if (value % 10 == 0) {
            return tens;
        }
        const std::string unit =
            value % 10 == 1 ? std::string("EIN") : hourName(value % 10);
        return unit + "+UND+" + tens;
    }

    /*
     * Places a sentence behind the cursor. With newIds every word gets the
     * next id, which is what the word wise colouring tells words apart by.
     */
    void place(Cursor &at, uint8_t &id, const char *text, bool lit,
               bool newIds = true) {
        bool glued = false;
        const uint8_t previous = currentWordId;
        while (*text) {
            const size_t length = strcspn(text, " +");
            if (newIds && !glued) {
                currentWordId = id++;
            }
            put(at, text, length, glued, lit);
            text += length;
            glued = *text == '+';
            if (*text) {
                text++;
            }
        }
        currentWordId = previous;
    }

    /* glued: part of the previous word, so no dark cell is needed. */
    void put(Cursor &at, const char *part, uint8_t length, bool glued,
             bool lit) {
        uint8_t row = at.row;
        uint8_t start = at.col + (at.first || glued ? 0 : 1);

        for (; row < rowsWordMatrix(); row++, start = 0) {
            for (uint8_t col = start; col + length <= colsWordMatrix(); col++) {
                if (strncmp(line(row) + col, part, length) != 0) {
                    continue;
                }
                if (lit) {
                    // setFrontMatrixPixel() counts columns from the right
                    for (uint8_t i = 0; i < length; i++) {
                        setFrontMatrixPixel(row, colsWordMatrix() - 1 - col - i);
                    }
                }
                at.row = row;
                at.col = col + length;
                at.first = false;
                return;
            }
        }
        placedAll = false;
    }
};

De15x15_t _de15x15;
