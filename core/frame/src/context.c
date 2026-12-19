#include "context.h"

#include <string.h>

static JuiEngine *active_engine;

JuiEngine *context_engine(void) {
    return active_engine;
}

void jui_frame_enter(JuiEngine *engine) {
    active_engine = engine;
}

bool context_node(uint32_t node) {
    return active_engine != 0 && node < active_engine->frame.nodes;
}

uint32_t context_min(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t remote_slots(const JuiEngine *engine) {
    uint32_t remote = 0;
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bool open = engine->catalog_of[slot] == jui_catalog_basic || engine->catalog_of[slot] == jui_catalog_count;
        remote |= open ? 1u << slot : 0;
    }
    return remote;
}

JuiValue context_slot_value(uint32_t node, uint32_t slot) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    uint32_t item = active_engine->frame.index[node];
    uint32_t row = active_engine->frame.row[node];
    JuiExprInput input = {jui_component_field(&active_engine->tables, row, slot), &active_engine->data,
                          active_engine->frame.context[node], item == jui_row_none ? 0 : item};
    JuiRoute route = {jui_component_surface(&active_engine->tables, row), RECORDS_NONE, 0, false, true, false, 0,
                      remote_slots(active_engine)};
    if (input.program.length == 0 || jui_eval_route(&active_engine->expr, input, &route, &value).state != jui_routed_value) {
        memset(&value, 0, sizeof value);
    }
    return value;
}

static const uint8_t field_label[] = {'l', 'a', 'b', 'e', 'l'};
static const uint8_t field_value[] = {'v', 'a', 'l', 'u', 'e'};
static const uint8_t field_message[] = {'m', 'e', 's', 's', 'a', 'g', 'e'};
static const uint8_t field_condition[] = {'c', 'o', 'n', 'd', 'i', 't', 'i', 'o', 'n'};
static const uint8_t field_title[] = {'t', 'i', 't', 'l', 'e'};

static JuiBytes field_key(uint32_t field) {
    switch (field) {
    case sdk_option_label: return (JuiBytes){field_label, sizeof field_label};
    case sdk_option_message: return (JuiBytes){field_message, sizeof field_message};
    case sdk_option_condition: return (JuiBytes){field_condition, sizeof field_condition};
    case sdk_option_title: return (JuiBytes){field_title, sizeof field_title};
    default: return (JuiBytes){field_value, sizeof field_value};
    }
}

static JuiValue option_eval(uint32_t node, uint32_t option) {
    uint32_t field = (option >> sdk_option_field_shift & sdk_option_field_mask) - 1;
    JuiValue list = context_slot_value(node, option & sdk_option_slot_mask);
    JuiValue item = jui_expr_item(&active_engine->expr, &active_engine->data, list, option >> sdk_option_index_shift);
    JuiBytes key = field_key(field);
    bool keyed = item.type == jui_type_object || item.type == jui_type_node;
    return keyed ? jui_expr_key(&active_engine->expr, &active_engine->data, item, key) : item;
}

JuiValue context_eval(uint32_t node, uint32_t slot) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    uint32_t base = slot & sdk_option_slot_mask;
    if (!context_node(node)) {
        return value;
    }
    if (base == sdk_ref_model || base == sdk_ref_argument) {
        return context_reference(node, slot);
    }
    if (base == sdk_ref_row || base == sdk_ref_scratch) {
        return context_package_text(slot);
    }
    if (base == sdk_ref_local) {
        return context_local_text(node);
    }
    return (slot >> sdk_option_field_shift & sdk_option_field_mask) != 0 ? option_eval(node, slot) : context_slot_value(node, slot);
}

JuiBytes context_text(uint32_t node, uint32_t slot) {
    JuiBytes text = {0, 0};
    JuiValue value = context_eval(node, slot);
    if (jui_expr_text(&active_engine->expr, value, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

uint32_t context_keep_text(JuiBytes text) {
    JuiFrame *frame = &active_engine->frame;
    uint32_t offset = frame->text_used;
    if (text.length > jui_frame_text_bytes - offset) {
        frame->refused++;
        return offset;
    }
    if (text.length > 0) {
        memcpy(frame->text + offset, text.bytes, text.length);
    }
    frame->text_used += text.length;
    return offset;
}

void context_draw(uint32_t kind, JuiRect rect, uint32_t style, JuiBytes text) {
    JuiFrame *frame = &active_engine->frame;
    if (frame->draw_count >= jui_draw_cap) {
        frame->refused++;
        return;
    }
    JuiDraw *draw = &frame->draws[frame->draw_count];
    draw->kind = kind;
    draw->point = rect.point;
    draw->size = rect.size;
    draw->style = style;
    draw->text_offset = context_keep_text(text);
    draw->text_length = frame->text_used - draw->text_offset;
    draw->clip = frame->clip[frame->current];
    draw->node = frame->current;
    frame->draw_count++;
}
