#include "context.h"

#include "core/host/host.h"

enum {
    value_bytes = 32,
    decimal_base = 10,
    decimals_largest = 6,
    digits_largest = 10,
    compact_steps = 3,
    symbol_minus = 0,
    symbol_point = 1,
    symbol_percent = 2
};

typedef struct {
    uint8_t bytes[value_bytes];
    uint32_t used;
} ValueText;

static ValueText value_text;
static const uint8_t digit_marks[] = "0123456789";
static const uint8_t symbol_marks[] = "-.%";
static const uint8_t compact_marks[] = "GMk";
static const uint32_t compact_units[compact_steps] = {1000000000u, 1000000u, 1000u};

static void put(uint8_t byte) {
    if (value_text.used < value_bytes) {
        value_text.bytes[value_text.used] = byte;
        value_text.used++;
    }
}

static void put_digits(uint32_t number, uint32_t width) {
    uint8_t digits[digits_largest];
    uint32_t count = 0;
    do {
        digits[count] = digit_marks[number % decimal_base];
        count++;
        number /= decimal_base;
    } while ((number > 0 || count < width) && count < digits_largest);
    for (uint32_t index = count; index > 0; index--) {
        put(digits[index - 1]);
    }
}

static void put_compact(uint32_t whole) {
    for (uint32_t step = 0; step < compact_steps; step++) {
        uint32_t unit = compact_units[step];
        if (whole >= unit) {
            uint32_t tenths = whole / (unit / decimal_base) % decimal_base;
            put_digits(whole / unit, 1);
            if (tenths > 0) {
                put(symbol_marks[symbol_point]);
                put(digit_marks[tenths]);
            }
            put(compact_marks[step]);
            return;
        }
    }
    put_digits(whole, 1);
}

static void put_whole(uint32_t whole, bool compact) {
    if (compact) {
        put_compact(whole);
        return;
    }
    put_digits(whole, 1);
}

static uint32_t unit_of(uint32_t decimals) {
    uint32_t unit = 1;
    for (uint32_t i = 0; i < decimals && i < decimals_largest; i++) {
        unit *= decimal_base;
    }
    return unit;
}

static JuiBytes formatted(int32_t value, uint32_t format) {
    uint32_t decimals = format & sdk_format_decimals_mask;
    uint32_t unit = unit_of(decimals);
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    value_text.used = 0;
    if (value < 0) {
        put(symbol_marks[symbol_minus]);
    }
    bool compact = (format & sdk_format_compact) != 0;
    put_whole(magnitude / unit, compact);
    if (!compact && unit > 1) {
        put(symbol_marks[symbol_point]);
        put_digits(magnitude % unit, decimals);
    }
    if ((format & sdk_format_percent) != 0) {
        put(symbol_marks[symbol_percent]);
    }
    return (JuiBytes){value_text.bytes, value_text.used};
}

static uint32_t style_of(uint32_t style) {
    return style < sdk_style_count ? style : sdk_style_body;
}

SdkSize sdk_value_size(int32_t value, uint32_t format, uint32_t style) {
    return context_engine() != 0 ? jui_host_text_size(formatted(value, format), style_of(style), sdk_pack_mask) : 0;
}

void sdk_value_draw(int32_t value, uint32_t format, SdkPoint point, uint32_t style) {
    if (context_engine() == 0) {
        return;
    }
    JuiBytes text = formatted(value, format);
    JuiRect rect = {point, jui_host_text_size(text, style_of(style), sdk_pack_mask)};
    context_draw(jui_draw_text, rect, style_of(style), text);
}
