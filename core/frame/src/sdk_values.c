#include "items.h"

#include <string.h>

#include "core/host/host.h"

enum {
    value_bytes = 32,
    decimal_base = 10,
    compact_steps = 4,
    digits_most = 20,
    symbol_minus = 0,
    symbol_point = 1,
    symbol_percent = 2
};

typedef struct {
    uint8_t bytes[value_bytes];
    uint32_t used;
} ValueText;

static ValueText figure;

static const uint8_t zero_mark[] = "0";
static const uint8_t symbol_marks[] = "-.%";
static const uint8_t compact_marks[] = "TGMk";
static const uint64_t compact_units[compact_steps] = {1000000000000, 1000000000, 1000000, 1000};
static const uint8_t no_figure[] = {0xE2, 0x80, 0x93};
static const int64_t figure_most = 9007199254740991;

__attribute__((noinline)) static void put(ValueText *out, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length && out->used < value_bytes; i++) {
        out->bytes[out->used] = bytes[i];
        out->used++;
    }
}

static void put_digits(ValueText *out, uint64_t number, uint32_t width) {
    uint8_t digits[digits_most];
    uint32_t count = items_digits(digits, number);
    for (uint32_t i = count; i < width && i < digits_most; i++) {
        put(out, zero_mark, 1);
    }
    put(out, digits, count);
}

static void put_whole(ValueText *out, uint64_t whole, bool compact) {
    uint32_t step = 0;
    while (step < compact_steps && (!compact || whole < compact_units[step])) {
        step++;
    }
    uint64_t unit = step < compact_steps ? compact_units[step] : 1;
    put_digits(out, whole / unit, 1);
    if (unit > 1) {
        uint64_t tenths = whole / (unit / decimal_base) % decimal_base;
        if (tenths > 0) {
            put(out, &symbol_marks[symbol_point], 1);
            put_digits(out, tenths, 1);
        }
        put(out, &compact_marks[step], 1);
    }
}

static uint64_t unit_of(uint32_t decimals) {
    uint64_t unit = 1;
    for (uint32_t i = 0; i < decimals; i++) {
        unit *= decimal_base;
    }
    return unit;
}

static void format_into(ValueText *out, int64_t value, uint32_t format) {
    uint32_t decimals = format & sdk_format_decimals_mask;
    uint64_t unit = unit_of(decimals);
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    out->used = 0;
    if (value < 0 && (format & sdk_format_unsigned) == 0) {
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
}

static JuiBytes formatted(ValueText *out, int64_t value, uint32_t format) {
    format_into(out, value, format);
    return (JuiBytes){out->bytes, out->used};
}

static uint32_t style_of(uint32_t style) {
    return style < sdk_style_count ? style : sdk_style_body;
}

SdkSize sdk_value_size(int64_t value, uint32_t format, uint32_t style) {
    ValueText out;
    return context_engine() != 0 ? jui_host_text_size(formatted(&out, value, format), style_of(style), sdk_pack_mask) : 0;
}

void sdk_value_draw(int64_t value, uint32_t format, SdkPoint point, uint32_t style) {
    if (context_engine() == 0) {
        return;
    }
    ValueText out;
    JuiBytes text = formatted(&out, value, format);
    JuiRect rect = {point, jui_host_text_size(text, style_of(style), sdk_pack_mask)};
    context_draw(jui_draw_text, rect, style_of(style), text);
}

void sdk_unshown(SdkNode node) {
    JuiEngine *engine = context_engine();
    if (context_node(node) && !engine->call_unheld) {
        jui_component_note(&engine->tables, engine->frame.row[node], jui_note_unshown);
    }
}

JuiBytes context_figure(void) {
    return (JuiBytes){figure.bytes, figure.used};
}

uint32_t sdk_figure(SdkNode node, uint32_t slot, uint32_t item, uint32_t format) {
    JuiValue value;
    if (item == 0) {
        context_eval(node, slot, &value);
    } else {
        items_value(node, slot, item - 1, &value);
    }
    if (value.type == jui_type_number && jui_expr_held_raw(&value, figure_most)) {
        format_into(&figure, jui_expr_whole_raw(&value), format);
        return sdk_ref_figure;
    }
    figure.used = 0;
    put(&figure, no_figure, sizeof no_figure);
    if (value.type > jui_type_null) {
        sdk_unshown(node);
    }
    return sdk_ref_figure;
}
