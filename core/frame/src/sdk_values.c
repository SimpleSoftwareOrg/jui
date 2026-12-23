#include "items.h"

#include "core/host/host.h"

enum {
    value_bytes = 32,
    decimal_base = 10,
    decimals_largest = 6,
    compact_steps = 3,
    symbol_minus = 0,
    symbol_point = 1,
    symbol_percent = 2
};

typedef struct {
    uint8_t bytes[value_bytes];
    uint32_t used;
} ValueText;

static const uint8_t zero_mark[] = "0";
static const uint8_t symbol_marks[] = "-.%";
static const uint8_t compact_marks[] = "GMk";
static const uint32_t compact_units[compact_steps] = {1000000000u, 1000000u, 1000u};

static void put(ValueText *out, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length && out->used < value_bytes; i++) {
        out->bytes[out->used] = bytes[i];
        out->used++;
    }
}

static void put_digits(ValueText *out, uint32_t number, uint32_t width) {
    uint8_t digits[items_digit_cap];
    uint32_t count = items_digits(digits, number);
    for (uint32_t i = count; i < width && i < items_digit_cap; i++) {
        put(out, zero_mark, 1);
    }
    put(out, digits, count);
}

static void put_whole(ValueText *out, uint32_t whole, bool compact) {
    uint32_t step = 0;
    while (step < compact_steps && (!compact || whole < compact_units[step])) {
        step++;
    }
    uint32_t unit = step < compact_steps ? compact_units[step] : 1;
    put_digits(out, whole / unit, 1);
    if (unit > 1) {
        uint32_t tenths = whole / (unit / decimal_base) % decimal_base;
        if (tenths > 0) {
            put(out, &symbol_marks[symbol_point], 1);
            put_digits(out, tenths, 1);
        }
        put(out, &compact_marks[step], 1);
    }
}

static uint32_t unit_of(uint32_t decimals) {
    uint32_t unit = 1;
    for (uint32_t i = 0; i < decimals && i < decimals_largest; i++) {
        unit *= decimal_base;
    }
    return unit;
}

static JuiBytes formatted(ValueText *out, int32_t value, uint32_t format) {
    uint32_t decimals = format & sdk_format_decimals_mask;
    uint32_t unit = unit_of(decimals);
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    out->used = 0;
    if (value < 0) {
        put(out, &symbol_marks[symbol_minus], 1);
    }
    bool compact = (format & sdk_format_compact) != 0;
    put_whole(out, magnitude / unit, compact);
    if (!compact && unit > 1) {
        put(out, &symbol_marks[symbol_point], 1);
        put_digits(out, magnitude % unit, decimals);
    }
    if ((format & sdk_format_percent) != 0) {
        put(out, &symbol_marks[symbol_percent], 1);
    }
    return (JuiBytes){out->bytes, out->used};
}

static uint32_t style_of(uint32_t style) {
    return style < sdk_style_count ? style : sdk_style_body;
}

SdkSize sdk_value_size(int32_t value, uint32_t format, uint32_t style) {
    ValueText out;
    return context_engine() != 0 ? jui_host_text_size(formatted(&out, value, format), style_of(style), sdk_pack_mask) : 0;
}

void sdk_value_draw(int32_t value, uint32_t format, SdkPoint point, uint32_t style) {
    if (context_engine() == 0) {
        return;
    }
    ValueText out;
    JuiBytes text = formatted(&out, value, format);
    JuiRect rect = {point, jui_host_text_size(text, style_of(style), sdk_pack_mask)};
    context_draw(jui_draw_text, rect, style_of(style), text);
}
