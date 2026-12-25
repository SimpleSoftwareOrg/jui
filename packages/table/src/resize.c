#include "parts.h"

enum {
    sort_mask = 3,
    dragging_bit = 4,
    shape_shift = 3,
    shape_mask = 31,
    width_shift = 8,
    width_mask = 65535,
    resize_edge = 8,
    resize_step = 16,
    column_least = 24,
    content_shift = 24,
    content_unit = 4,
    content_mask = 255,
    kept_bit = 32768,
    look_shift = 8,
    look_mask = 127,
    look_factor = 31
};

uint32_t table_column_sort(SdkNode column) {
    return sdk_state(column) & sort_mask;
}

void table_set_column_sort(SdkNode column, uint32_t sort) {
    sdk_set_state(column, (sdk_state(column) & ~(uint32_t)sort_mask) | (sort & sort_mask));
}

uint32_t table_figure_shape(SdkNode column) {
    return sdk_state(column) >> shape_shift & shape_mask;
}

void table_set_figure_shape(SdkNode column, uint32_t shape) {
    uint32_t state = (sdk_state(column) & ~((uint32_t)shape_mask << shape_shift)) | (shape & shape_mask) << shape_shift;
    if (state != sdk_state(column)) {
        sdk_set_state(column, state);
    }
}

static uint32_t width_bits(SdkNode column) {
    return sdk_state(column) >> width_shift & width_mask;
}

uint32_t table_resized_width(SdkNode column) {
    uint32_t bits = width_bits(column);
    return (bits & kept_bit) == 0 ? bits : 0;
}

static uint32_t look_of(SdkNode column) {
    uint32_t tokens = sdk_token(sdk_token_line_height_body) * look_factor + sdk_token(sdk_token_control_padding);
    return ((tokens ^ sdk_text_hash(column, table_data_column_field)) % look_mask) << look_shift | kept_bit;
}

uint32_t table_kept_width(SdkNode column) {
    uint32_t bits = width_bits(column);
    return (bits & ~(uint32_t)content_mask) == look_of(column) ? (bits & content_mask) * content_unit : 0;
}

void table_keep_width(SdkNode column, uint32_t width) {
    uint32_t units = table_less((table_more(width, table_kept_width(column)) + content_unit - 1) / content_unit, content_mask);
    uint32_t state = (sdk_state(column) & ~((uint32_t)width_mask << width_shift)) | (look_of(column) | units) << width_shift;
    if (state != sdk_state(column)) {
        sdk_set_state(column, state);
    }
}

static void set_width(SdkNode column, uint32_t width) {
    uint32_t kept = sdk_state(column) & (sort_mask | dragging_bit | shape_mask << shape_shift);
    uint32_t clamped = table_less(table_more(width, column_least), kept_bit - 1);
    sdk_set_state(column, kept | clamped << width_shift);
}

static void set_dragging(SdkNode column, bool dragging) {
    uint32_t state = sdk_state(column) & ~(uint32_t)dragging_bit;
    sdk_set_state(column, state | (dragging ? dragging_bit : 0));
}

void table_resize_area(SdkNode column, SdkPoint point, SdkSize size) {
    uint32_t edge = table_less(resize_edge, sdk_width(size));
    SdkPoint corner = sdk_point(sdk_left(point) + sdk_width(size) - edge, sdk_top(point));
    sdk_drag_area(column, corner, sdk_size(edge, sdk_height(size)));
}

static bool on_edge(SdkNode column, SdkPoint where) {
    uint32_t width = sdk_width(sdk_child_size(column));
    return sdk_left(where) + resize_edge >= width;
}

static bool stepped(SdkNode column, uint32_t key) {
    if ((sdk_modifiers() & sdk_modifier_alt) == 0 || (key != sdk_key_word_left && key != sdk_key_word_right)) {
        return false;
    }
    uint32_t width = sdk_width(sdk_child_size(column));
    set_width(column, key == sdk_key_word_right ? width + resize_step : (width > resize_step ? width - resize_step : 0));
    return true;
}

bool table_resizing(SdkNode column, uint32_t kind, uint32_t argument) {
    bool dragging = (sdk_state(column) & dragging_bit) != 0;
    if (kind == sdk_event_press && on_edge(column, argument)) {
        set_dragging(column, true);
        return true;
    }
    if (kind == sdk_event_drag) {
        set_width(column, sdk_left(argument));
        return true;
    }
    if (kind == sdk_event_release && dragging) {
        set_dragging(column, false);
        return true;
    }
    return kind == sdk_event_key && stepped(column, argument);
}

uint32_t table_content_width(SdkNode column) {
    return (sdk_state(column) >> content_shift & content_mask) * content_unit;
}

void table_widen(SdkNode column, uint32_t width) {
    table_set_content(column, width / content_unit * content_unit);
}

void table_set_content(SdkNode column, uint32_t width) {
    uint32_t units = table_less((width + content_unit - 1) / content_unit, content_mask);
    uint32_t state = sdk_state(column) & ~((uint32_t)content_mask << content_shift);
    state |= units << content_shift;
    if (state != sdk_state(column)) {
        sdk_set_state(column, state);
    }
}
