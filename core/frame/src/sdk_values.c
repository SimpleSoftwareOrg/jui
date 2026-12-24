#include "items.h"

#include <string.h>

#include "core/host/host.h"

enum {
    value_bytes = 32,
    decimal_base = 10,
    decimals_largest = 6,
    compact_steps = 4,
    digits_most = 20,
    figure_decimals_bits = 4,
    figure_flags_shift = 12,
    figure_flags_mask = 7,
    figure_slot_shift = 15,
    figure_slot_mask = 15,
    figure_item_shift = 19,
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
static const uint8_t compact_marks[] = "TGMk";
static const uint64_t compact_units[compact_steps] = {1000000000000, 1000000000, 1000000, 1000};
static const uint8_t no_figure[] = {0xE2, 0x80, 0x93};
static const int64_t figure_most = 9007199254740991;

static void put(ValueText *out, const uint8_t *bytes, uint32_t length) {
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

static uint32_t unit_of(uint32_t decimals) {
    uint32_t unit = 1;
    for (uint32_t i = 0; i < decimals && i < decimals_largest; i++) {
        unit *= decimal_base;
    }
    return unit;
}

static JuiBytes formatted(ValueText *out, int64_t value, uint32_t format) {
    uint32_t decimals = format & sdk_format_decimals_mask;
    uint32_t unit = unit_of(decimals);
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

uint32_t sdk_figure(uint32_t slot, uint32_t item, uint32_t format) {
    uint32_t flags = format >> figure_decimals_bits & figure_flags_mask;
    uint32_t place = item << figure_item_shift | (slot & figure_slot_mask) << figure_slot_shift;
    return sdk_ref_figure | (format & sdk_format_decimals_mask) << sdk_option_field_shift | flags << figure_flags_shift | place;
}

void sdk_unshown(SdkNode node) {
    JuiEngine *engine = context_engine();
    if (context_node(node) && !engine->call_unheld) {
        jui_component_note(&engine->tables, engine->frame.row[node], jui_note_unshown);
    }
}

JuiValue context_figure(uint32_t node, uint32_t reference) {
    static ValueText kept;
    uint32_t item = reference >> figure_item_shift;
    uint32_t slot = reference >> figure_slot_shift & figure_slot_mask;
    uint32_t format = reference >> sdk_option_field_shift & (sdk_format_decimals_mask | figure_flags_mask << figure_decimals_bits);
    JuiValue value = item == 0 ? context_slot_value(node, slot) : items_value(node, slot, item - 1);
    bool shown = value.type == jui_type_number && jui_expr_held(value, figure_most);
    if (!shown && value.type > jui_type_null) {
        sdk_unshown(node);
    }
    int64_t whole = jui_expr_whole(value);
    memset(&value, 0, sizeof value);
    value.type = jui_type_string;
    value.text = shown ? formatted(&kept, whole, format) : (JuiBytes){no_figure, sizeof no_figure};
    return value;
}
