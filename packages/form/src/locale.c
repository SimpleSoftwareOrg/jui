#include "parts.h"

enum {
    code_bytes = 3,
    language_bytes = 2,
    symbol_bytes = 3,
    upper_to_lower = 'a' - 'A'
};

typedef struct {
    uint8_t code[code_bytes];
    uint8_t length;
    uint8_t bytes[symbol_bytes];
} MoneySymbol;

static const uint8_t point_group_languages[] = "deesitnlptidtrdaelrohrslsris";
static const uint8_t space_group_languages[] = "frruukplcsskhufisvnbnobgltlvetbekk";
static const uint8_t before_languages[] = "enjazhkothhenlhims";
static const MoneySymbol money_symbols[] = {
    {{'E', 'U', 'R'}, 3, {0xE2, 0x82, 0xAC}},
    {{'U', 'S', 'D'}, 1, {'$', 0, 0}},
    {{'G', 'B', 'P'}, 2, {0xC2, 0xA3, 0}},
    {{'J', 'P', 'Y'}, 2, {0xC2, 0xA5, 0}},
};

static uint8_t lower(uint8_t byte) {
    return byte >= 'A' && byte <= 'Z' ? (uint8_t)(byte + upper_to_lower) : byte;
}

static bool among(const uint8_t *languages, uint32_t bytes, const uint8_t *language) {
    bool found = false;
    for (uint32_t i = 0; i + language_bytes <= bytes; i += language_bytes) {
        found = found || (languages[i] == language[0] && languages[i + 1] == language[1]);
    }
    return found;
}

static bool brazil(const uint8_t *tag, uint32_t length) {
    return length >= language_bytes * form_halves + 1 && tag[language_bytes + 1] == 'B' && tag[language_bytes + form_halves] == 'R';
}

FormMoneyStyle form_money_locale(const uint8_t *tag, uint32_t length) {
    FormMoneyStyle style = {',', ' ', 0, false};
    if (length < language_bytes || (length > language_bytes && tag[language_bytes] != '-')) {
        return style;
    }
    uint8_t language[language_bytes] = {lower(tag[0]), lower(tag[1])};
    bool point_group = among(point_group_languages, sizeof point_group_languages - 1, language);
    bool space_group = among(space_group_languages, sizeof space_group_languages - 1, language);
    style.decimal = point_group || space_group ? ',' : '.';
    style.group = point_group ? '.' : space_group ? ' ' : ',';
    style.before = among(before_languages, sizeof before_languages - 1, language) || brazil(tag, length);
    return style;
}

static MoneySymbol symbol_of(const uint8_t *code) {
    MoneySymbol found = {{code[0], code[1], code[form_halves]}, code_bytes, {code[0], code[1], code[form_halves]}};
    for (uint32_t i = 0; i < sizeof money_symbols / sizeof money_symbols[0]; i++) {
        const MoneySymbol *entry = &money_symbols[i];
        bool same = entry->code[0] == code[0] && entry->code[1] == code[1] && entry->code[form_halves] == code[form_halves];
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

uint32_t form_money_text(int64_t minor, FormMoneyStyle style, const uint8_t *code, uint8_t *out, uint32_t capacity) {
    MoneySymbol symbol = symbol_of(code);
    uint32_t negative = minor < 0 ? 1 : 0;
    uint32_t spaced = symbol.length == code_bytes ? 1 : 0;
    uint32_t head = negative + (style.before ? symbol.length + spaced : 0);
    uint32_t tail = style.before ? 0 : symbol.length + 1;
    uint32_t count = 0;
    if (head + tail < capacity && minor != INT64_MIN) {
        count = form_money_format(negative != 0 ? -minor : minor, style, out + head, capacity - head - tail);
    }
    if (count == 0) {
        return 0;
    }
    out[0] = negative != 0 ? '-' : out[0];
    if (style.before) {
        out[put_symbol(out, negative, symbol)] = spaced != 0 ? ' ' : out[head];
        return head + count;
    }
    out[head + count] = ' ';
    return put_symbol(out, head + count + 1, symbol);
}
