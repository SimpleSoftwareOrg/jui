#include "items.h"

#include "core/frame/refuse.h"
#include <string.h>

#include "core/frame/window.h"

enum {
    row_path_bytes = 256
};

static const uint8_t slash_byte[] = "/";
static uint8_t row_path[row_path_bytes];
static JuiRange package_windows[records_cap_catalog];

uint32_t sdk_text_byte(SdkNode node, uint32_t slot, uint32_t index) {
    JuiBytes text = context_text(node, slot);
    return index < text.length ? text.bytes[index] : sdk_byte_end;
}

bool jui_frame_range_inside(JuiRange range, uintptr_t address, uintptr_t size) {
    return address >= range.start && address <= range.end && size <= range.end - address;
}

void jui_frame_package_window(JuiEngine *engine, const SdkPackage *package, uintptr_t start, uintptr_t end) {
    if (engine == 0 || package == 0) {
        return;
    }
    uint32_t slot = context_package_slot(engine->packages, records_cap_catalog, package);
    if (slot < records_cap_catalog) {
        package_windows[slot] = (JuiRange){start, end};
    }
}

void jui_frame_package_windows_clear(void) {
    memset(package_windows, 0, sizeof package_windows);
}

static uintptr_t pointer_address(const void *pointer) {
    uintptr_t value = 0;
    memcpy(&value, &pointer, sizeof value);
    return value;
}

static uint32_t package_index(const JuiEngine *engine, SdkNode node) {
    const SdkPackage *package = engine->call_package;
    if (package == 0 && context_node(node)) {
        uint32_t catalog = jui_component_catalog(&engine->tables, engine->frame.row[node]);
        bool loaded = catalog > jui_catalog_basic && catalog < jui_catalog_count;
        package = loaded ? engine->packages[catalog - jui_catalog_basic - 1] : 0;
    }
    return package != 0 ? context_package_slot(engine->packages, records_cap_catalog, package) : records_cap_catalog;
}

static bool range_allowed(JuiRange window, const void *pointer, uint32_t length) {
    return length == 0 || (pointer != 0 && jui_frame_range_inside(window, pointer_address(pointer), length));
}

bool context_span_allowed(uint32_t node, const SdkTextSpan *span) {
    const JuiEngine *engine = context_engine();
    uint32_t index = engine != 0 ? package_index(engine, node) : records_cap_catalog;
    if (index >= records_cap_catalog) {
        return true;
    }
    JuiRange window = package_windows[index];
    if (window.start == 0 && window.end == 0) {
        return true;
    }
    bool span_ok = jui_frame_range_inside(window, pointer_address(span), sizeof *span);
    return span_ok && range_allowed(window, span->buffer, span->capacity);
}

uint32_t sdk_text_copy(SdkNode node, uint32_t slot, const SdkTextSpan *span) {
    if (span != 0 && !context_span_allowed(node, span)) {
        return 0;
    }
    JuiBytes text = context_text(node, slot);
    if (span == 0) {
        return text.length;
    }
    uint32_t available = span->offset < text.length ? text.length - span->offset : 0;
    uint32_t copy = context_min(available, span->capacity);
    if (span->buffer != 0 && copy > 0) {
        memcpy(span->buffer, text.bytes + span->offset, copy);
    }
    return text.length;
}

void sdk_scratch_clear(void) {
    JuiEngine *engine = context_engine();
    if (engine != 0) {
        engine->frame.reads.scratch_used = 0;
    }
}

uint32_t sdk_scratch_put(uint32_t byte) {
    JuiEngine *engine = context_engine();
    if (engine == 0 || byte > UINT8_MAX) {
        return 0;
    }
    JuiFrame *frame = &engine->frame;
    if (frame->reads.scratch_used >= jui_scratch_bytes) {
        jui_frame_refuse(frame, jui_limit_text, jui_scratch_bytes, frame->current);
        return 0;
    }
    frame->reads.scratch[frame->reads.scratch_used] = byte & UINT8_MAX;
    frame->reads.scratch_used++;
    return frame->reads.scratch_used;
}

void sdk_row_key(SdkNode key_node, uint32_t key_slot) {
    JuiEngine *engine = context_engine();
    if (engine != 0) {
        engine->frame.reads.row_key_node = key_node;
        engine->frame.reads.row_key_slot = key_slot;
    }
}

uint32_t sdk_row_field(SdkNode node, uint32_t slot, uint32_t row) {
    JuiEngine *engine = context_engine();
    if (!context_node(node) || !context_node(engine->frame.reads.row_key_node)) {
        return sdk_ref_row;
    }
    JuiFrame *frame = &engine->frame;
    uint32_t index = frame->reads.row_field_next % jui_row_field_cap;
    JuiRowField field = {node, slot, row, frame->reads.row_key_node, frame->reads.row_key_slot};
    frame->reads.row_fields[index] = field;
    frame->reads.row_field_next = index + 1;
    return sdk_ref_row | (index + 1) << sdk_option_index_shift;
}

static void scratch_text(JuiValue *value) {
    memset(value, 0, sizeof *value);
    JuiFrame *frame = &context_engine()->frame;
    value->type = jui_type_string;
    value->text.bytes = frame->reads.scratch;
    value->text.length = frame->reads.scratch_used;
}

static void key_value(const JuiRowField *field, JuiValue *value) {
    if (field->key_slot == sdk_ref_scratch) {
        scratch_text(value);
    } else {
        context_slot_value(field->key_node, field->key_slot, value);
    }
}

static void read_row_key(const JuiRowField *field, const JuiValue *item, JuiValue *value) {
    JuiEngine *engine = context_engine();
    JuiExprStore store = {&engine->expr, &engine->data};
    JuiBytes key = {0, 0};
    JuiValue key_val;
    key_value(field, &key_val);
    bool named = jui_expr_text_raw(&engine->expr, &key_val, &key) == jui_expr_ok;
    bool keyed = item->type == jui_type_object || item->type == jui_type_node;
    if (named && keyed && key.length > 0) {
        jui_expr_key_raw(&store, item, &key, value);
    }
}

static void row_value(uint32_t reference, JuiValue *value) {
    memset(value, 0, sizeof *value);
    uint32_t index = reference >> sdk_option_index_shift;
    JuiEngine *engine = context_engine();
    if (index == 0 || index > jui_row_field_cap) {
        return;
    }
    const JuiRowField *field = &engine->frame.reads.row_fields[index - 1];
    if (!context_node(field->node) || !context_node(field->key_node)) {
        return;
    }
    JuiExprStore store = {&engine->expr, &engine->data};
    JuiValue list;
    JuiValue item;
    context_slot_value(field->node, field->slot, &list);
    jui_expr_item_raw(&store, &list, field->row, &item);
    read_row_key(field, &item, value);
}

static uint32_t put_bytes(uint8_t *out, uint32_t used, JuiBytes bytes) {
    if (used > row_path_bytes || bytes.length > row_path_bytes - used) {
        return row_path_bytes + 1;
    }
    memcpy(out + used, bytes.bytes, bytes.length);
    return used + bytes.length;
}

bool context_row_path(uint32_t reference, JuiBytes *path) {
    uint32_t index = reference >> sdk_option_index_shift;
    if (index == 0 || index > jui_row_field_cap) {
        return false;
    }
    const JuiRowField *field = &context_engine()->frame.reads.row_fields[index - 1];
    JuiBytes base = {0, 0};
    bool live = context_node(field->node) && context_node(field->key_node);
    JuiBytes key = live ? context_text(field->key_node, field->key_slot) : base;
    if (key.length == 0 || !context_slot_path(field->node, field->slot, &base)) {
        return false;
    }
    JuiBytes slash = {slash_byte, 1};
    uint8_t digits[items_digit_cap];
    JuiBytes row = {digits, items_digits(digits, field->row)};
    uint32_t used = put_bytes(row_path, put_bytes(row_path, put_bytes(row_path, 0, base), slash), row);
    used = put_bytes(row_path, put_bytes(row_path, used, slash), key);
    *path = (JuiBytes){row_path, used};
    return used <= row_path_bytes;
}

void context_package_text(uint32_t reference, JuiValue *text) {
    uint32_t base = reference & sdk_option_slot_mask;
    if (base == sdk_ref_row) {
        row_value(reference, text);
        return;
    }
    scratch_text(text);
    if (base == sdk_ref_figure) {
        text->text = context_figure();
    } else if (base == sdk_ref_required) {
        text->text = jui_bytes_of("This field is required");
    }
}
