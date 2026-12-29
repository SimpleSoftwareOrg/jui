#include "packages/form/money.h"

enum {
    code_bytes = 3,
    language_bytes = 2,
    symbol_bytes = 3,
    sign_bytes = 4,
    checked_currencies = 3,
    first_wide_byte = 0x80,
    upper_to_lower = 'a' - 'A'
};

typedef struct {
    uint8_t code[code_bytes];
    uint8_t length;
    uint8_t bytes[symbol_bytes];
} MoneySymbol;

typedef struct {
    uint8_t code[code_bytes];
    uint8_t sign_len;
    uint8_t sign[sign_bytes];
} KnownCurrency;

enum {
    point_group_bytes = 28,
    space_group_bytes = 34,
    before_bytes = 18
};

typedef struct {
    uint8_t point_group[point_group_bytes];
    uint8_t space_group[space_group_bytes];
    uint8_t before[before_bytes];
} MoneyLanguages;

static const MoneyLanguages languages = {"deesitnlptidtrdaelrohrslsris", "frruukplcsskhufisvnbnobgltlvetbekk", "enjazhkothhenlhims"};
static const MoneySymbol money_symbols[] = {
    {{'E', 'U', 'R'}, 3, {0xE2, 0x82, 0xAC}},
    {{'U', 'S', 'D'}, 1, {'$', 0, 0}},
    {{'G', 'B', 'P'}, 2, {0xC2, 0xA3, 0}},
    {{'J', 'P', 'Y'}, 2, {0xC2, 0xA5, 0}},
};
static const KnownCurrency known_currencies[] = {
    {{'E', 'U', 'R'}, 3, {0xE2, 0x82, 0xAC, 0}},
    {{'U', 'S', 'D'}, 1, {'$', 0, 0, 0}},
    {{'G', 'B', 'P'}, 2, {0xC2, 0xA3, 0, 0}},
    {{'B', 'G', 'N'}, 4, {0xD0, 0xBB, 0xD0, 0xB2}},
};

static uint32_t lower(uint8_t byte) {
    return byte >= 'A' && byte <= 'Z' ? (uint32_t)byte + upper_to_lower : byte;
}

static bool among(const uint8_t *listed, uint32_t bytes, const uint32_t *language) {
    bool found = false;
    for (uint32_t i = 0; i + language_bytes <= bytes; i += language_bytes) {
        found = found || (listed[i] == language[0] && listed[i + 1] == language[1]);
    }
    return found;
}

static bool brazil(const uint8_t *tag, uint32_t length) {
    return length >= language_bytes * language_bytes + 1 && tag[language_bytes + 1] == 'B' && tag[language_bytes + language_bytes] == 'R';
}

FormMoneyStyle form_money_locale(const uint8_t *tag, uint32_t length) {
    FormMoneyStyle style = {',', ' ', 0, false, {'E', 'U', 'R'}};
    if (length < language_bytes || (length > language_bytes && tag[language_bytes] != '-')) {
        return style;
    }
    uint32_t language[language_bytes] = {lower(tag[0]), lower(tag[1])};
    bool point_group = among(languages.point_group, sizeof languages.point_group, language);
    bool space_group = among(languages.space_group, sizeof languages.space_group, language);
    style.decimal = point_group || space_group ? ',' : '.';
    style.group = point_group ? '.' : space_group ? ' ' : ',';
    style.before = among(languages.before, sizeof languages.before, language) || brazil(tag, length);
    return style;
}

static bool same_code(const uint8_t *first, const uint8_t *second) {
    return first[0] == second[0] && first[1] == second[1] && first[language_bytes] == second[language_bytes];
}

static MoneySymbol symbol_of(const uint8_t *code) {
    MoneySymbol found = {{code[0], code[1], code[language_bytes]}, code_bytes, {code[0], code[1], code[language_bytes]}};
    for (uint32_t i = 0; i < sizeof money_symbols / sizeof money_symbols[0]; i++) {
        const MoneySymbol *entry = &money_symbols[i];
        found = same_code(entry->code, code) ? *entry : found;
    }
    return found;
}

static bool ascii_letter(uint8_t byte) {
    uint32_t folded = lower(byte);
    return folded >= 'a' && folded <= 'z';
}

static bool has_bytes(const uint8_t *text, uint32_t length, const uint8_t *wanted, uint32_t size) {
    for (uint32_t place = 0; size <= length && place <= length - size; place++) {
        uint32_t matched = 0;
        while (matched < size && text[place + matched] == wanted[matched]) {
            matched++;
        }
        if (matched == size) {
            return true;
        }
    }
    return false;
}

static bool has_code(const uint8_t *text, uint32_t length, const uint8_t *code) {
    for (uint32_t place = 0; code_bytes <= length && place <= length - code_bytes; place++) {
        bool left = place == 0 || !ascii_letter(text[place - 1]);
        bool right = place + code_bytes == length || !ascii_letter(text[place + code_bytes]);
        bool same = lower(text[place]) == lower(code[0]) && lower(text[place + 1]) == lower(code[1]) &&
                    lower(text[place + language_bytes]) == lower(code[language_bytes]);
        if (left && right && same) {
            return true;
        }
    }
    return false;
}

static bool checked_currency(const uint8_t *code) {
    for (uint32_t i = 0; i < checked_currencies; i++) {
        if (same_code(known_currencies[i].code, code)) {
            return true;
        }
    }
    return false;
}

bool form_money_other_currency(const uint8_t *text, uint32_t length, const uint8_t *code) {
    if (!checked_currency(code)) {
        return false;
    }
    for (uint32_t i = 0; i < sizeof known_currencies / sizeof known_currencies[0]; i++) {
        const KnownCurrency *entry = &known_currencies[i];
        bool other = !same_code(entry->code, code);
        if (other && (has_code(text, length, entry->code) || has_bytes(text, length, entry->sign, entry->sign_len))) {
            return true;
        }
    }
    return false;
}

static uint32_t put_symbol(uint8_t *out, uint32_t used, MoneySymbol symbol) {
    for (uint32_t i = 0; i < symbol.length; i++) {
        out[used + i] = symbol.bytes[i];
    }
    return used + symbol.length;
}

typedef struct {
    uint32_t negative;
    uint32_t spaced;
    uint32_t head;
    uint32_t tail;
    bool before;
} MoneyPlace;

static MoneyPlace place_of(int64_t minor, FormMoneyStyle style, MoneySymbol symbol) {
    MoneyPlace place = {minor < 0 ? 1 : 0, symbol.length == code_bytes && symbol.bytes[0] < first_wide_byte ? 1 : 0, 0, 0, style.before};
    place.head = place.negative + (style.before ? symbol.length + place.spaced : 0);
    place.tail = style.before ? 0 : symbol.length + 1;
    return place;
}

static uint32_t placed(uint8_t *out, MoneyPlace place, MoneySymbol symbol, uint32_t count) {
    out[0] = place.negative != 0 ? '-' : out[0];
    if (place.before) {
        out[put_symbol(out, place.negative, symbol)] = place.spaced != 0 ? ' ' : out[place.head];
        return place.head + count;
    }
    out[place.head + count] = ' ';
    return put_symbol(out, place.head + count + 1, symbol);
}

uint32_t form_money_text(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity) {
    MoneySymbol symbol = symbol_of(style.code);
    MoneyPlace place = place_of(minor, style, symbol);
    bool room = place.head + place.tail < capacity && minor != INT64_MIN;
    int64_t magnitude = place.negative != 0 && room ? -minor : minor;
    uint32_t count = room ? form_money_format(magnitude, style, out + place.head, capacity - place.head - place.tail) : 0;
    return count == 0 ? 0 : placed(out, place, symbol, count);
}
