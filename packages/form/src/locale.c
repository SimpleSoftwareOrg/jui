#include "packages/form/money.h"

enum {
    code_bytes = 3,
    language_bytes = 2,
    symbol_bytes = 3,
    first_wide_byte = 0x80,
    upper_to_lower = 'a' - 'A'
};

typedef struct {
    uint8_t code[code_bytes];
    uint8_t length;
    uint8_t bytes[symbol_bytes];
} MoneySymbol;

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

static MoneySymbol symbol_of(const uint8_t *code) {
    MoneySymbol found = {{code[0], code[1], code[language_bytes]}, code_bytes, {code[0], code[1], code[language_bytes]}};
    for (uint32_t i = 0; i < sizeof money_symbols / sizeof money_symbols[0]; i++) {
        const MoneySymbol *entry = &money_symbols[i];
        bool same = entry->code[0] == code[0] && entry->code[1] == code[1] && entry->code[language_bytes] == code[language_bytes];
        found = same ? *entry : found;
    }
    return found;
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
