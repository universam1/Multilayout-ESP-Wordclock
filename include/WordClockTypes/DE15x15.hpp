#pragma once

#include "ClockType.hpp"

/*
 * Southern German, every minute in words. Grid from
 * universam1/wortuhr-generator (output/a-extras.txt). In the strings below
 * o, u and s stand for Ö, Ü and ẞ.
 *
 * Words are not listed with coordinates: a sentence is read left to right and
 * top to bottom, each part at its first occurrence after the previous one,
 * with a dark cell between words that share a row.
 */

class De15x15_t : public ClockType {
public:
    virtual LanguageAbbreviation usedLang() override {
        return LanguageAbbreviation::DE;
    };

    virtual uint8_t rowsWordMatrix() override { return 15; };
    virtual uint8_t colsWordMatrix() override { return 15; };
    virtual bool hasDreiviertel() override { return true; }
    virtual bool hasLed4x() override { return false; }

    bool showTime(uint8_t hour, uint8_t minute, bool itIs) override {
        const uint8_t next = (hour + 1) % 12;
        hour %= 12;
        Cursor at;

        put(at, "ES", FrontWord::es_ist, false, itIs);
        put(at, "IST", FrontWord::es_ist, false, itIs);

        if (minute == 0) {
            if (hour == 1) {
                put(at, "EIN", FrontWord::hour_1);
            } else {
                putHour(at, hour);
            }
            put(at, "UHR", FrontWord::uhr);
        } else if (minute == 15) {
            put(at, "VIER", FrontWord::viertel);
            put(at, "TEL", FrontWord::viertel, true);
            putHour(at, next);
        } else if (minute == 30) {
            put(at, "HALB", FrontWord::halb);
            putHour(at, next);
        } else if (minute == 45) {
            put(at, "DREI", FrontWord::dreiviertel);
            put(at, "VIER", FrontWord::dreiviertel, true);
            put(at, "TEL", FrontWord::dreiviertel, true);
            putHour(at, next);
        } else if (minute >= 20 && minute <= 40) {
            putNumber(at, minute < 30 ? 30 - minute : minute - 30);
            putDirection(at, minute > 30);
            put(at, "HALB", FrontWord::halb);
            putHour(at, next);
        } else {
            putNumber(at, minute < 30 ? minute : 60 - minute);
            putDirection(at, minute < 30);
            putHour(at, minute < 30 ? hour : next);
        }
        return true;
    }

    /* Single words, used by the countdown and the boot sequence. */
    void drawWord(FrontWord word) override {
        const uint8_t id = static_cast<uint8_t>(word);
        const uint8_t hour0 = static_cast<uint8_t>(FrontWord::hour_0);
        Cursor at;

        if (word == FrontWord::es_ist) {
            put(at, "ES", word);
            put(at, "IST", word);
        } else if (word == FrontWord::eins) {
            put(at, "EINS", word);
        } else if (word == FrontWord::uhr) {
            put(at, "UHR", word);
        } else if (id > hour0 && id <= hour0 + 12) {
            putHour(at, (id - hour0) % 12);
        } else if (word == FrontWord::min_5) {
            put(at, "FuNF", word);
        } else if (word == FrontWord::min_10) {
            put(at, "ZEHN", word);
        }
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

    static const char *line(uint8_t row) {
        static const char *const GRID[15] = {
            "WIRESHABENIST..", "JETZT.ISCH.VIER", "ACHTELFDREINEUN",
            "ZWEINSECHSIEBEN", "ZWoLFuNFUNDZEHN", "ZWANZIGPUNKTUHR",
            "MINUTEN.NACHVOR", "HALBDREIVIERTEL", "ZWoLFDREINSECHS",
            "SIEBENEUNELFuNF", "ACHTVIERZWEIUND", "FuNFVIERZWANZIG",
            "DREIsIGZEHN....", "FEIERABENDPROST", "MAHLZEITSERVUS."};
        return GRID[row];
    }

    /* glued: part of the previous word, so no dark cell is needed. */
    void put(Cursor &at, const char *text, FrontWord id, bool glued = false,
             bool lit = true) {
        const uint8_t length = strlen(text);
        uint8_t row = at.row;
        uint8_t start = at.col + (at.first || glued ? 0 : 1);

        for (; row < rowsWordMatrix(); row++, start = 0) {
            for (uint8_t col = start; col + length <= colsWordMatrix(); col++) {
                if (strncmp(line(row) + col, text, length) != 0) {
                    continue;
                }
                if (lit) {
                    const uint8_t previous = currentWordId;
                    currentWordId = static_cast<uint8_t>(id);
                    // setFrontMatrixPixel() counts columns from the right
                    for (uint8_t i = 0; i < length; i++) {
                        setFrontMatrixPixel(row, colsWordMatrix() - 1 - col - i);
                    }
                    currentWordId = previous;
                }
                at.row = row;
                at.col = col + length;
                at.first = false;
                return;
            }
        }
        placedAll = false;
    }

    void putHour(Cursor &at, uint8_t hour) {
        static const char *const HOURS[12] = {
            "ZWoLF", "EINS",   "ZWEI",  "DREI", "VIER", "FuNF",
            "SECHS", "SIEBEN", "ACHT",  "NEUN", "ZEHN", "ELF"};
        const uint8_t base = static_cast<uint8_t>(FrontWord::hour_0);
        put(at, HOURS[hour], static_cast<FrontWord>(base + (hour ? hour : 12)));
    }

    /* 1 to 19 */
    void putNumber(Cursor &at, uint8_t number) {
        static const char *const UNITS[13] = {
            "",      "EINS",   "ZWEI", "DREI", "VIER", "FuNF", "SECHS",
            "SIEBEN", "ACHT",  "NEUN", "ZEHN", "ELF",  "ZWoLF"};
        static const char *const TEENS[7] = {"DREI", "VIER", "FuNF", "SECH",
                                             "SIEB", "ACHT", "NEUN"};
        const FrontWord id = static_cast<FrontWord>(number); // min_1 ...
        if (number <= 12) {
            put(at, UNITS[number], id);
        } else {
            put(at, TEENS[number - 13], id);
            put(at, "ZEHN", id, true);
        }
    }

    void putDirection(Cursor &at, bool after) {
        if (after) {
            put(at, "NACH", FrontWord::nach);
        } else {
            put(at, "VOR", FrontWord::vor);
        }
    }
};

De15x15_t _de15x15;
