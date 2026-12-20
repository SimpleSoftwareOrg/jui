#include "core/engine/walk.h"

#include <string.h>

#include "core/eval/eval.h"
#include "core/components/basic/basic.h"
#include "parts.h"

static bool walkable(const JuiEngine *engine, uint32_t node) {
    return node < engine->frame.nodes;
}

static bool mounted(const JuiFrame *frame, uint32_t node) {
    for (uint32_t walked = node; walked < frame->nodes; walked = frame->parent[walked]) {
        if ((frame->unmounted[walked / jui_frame_hidden_bits] >> (walked % jui_frame_hidden_bits) & 1) != 0) {
            return false;
        }
    }
    return true;
}

uint32_t jui_walk_count(const JuiEngine *engine) {
    return engine->frame.nodes;
}

bool jui_walk_node(const JuiEngine *engine, uint32_t node, JuiWalkNode *out) {
    if (!walkable(engine, node)) {
        return false;
    }
    const JuiFrame *frame = &engine->frame;
    uint32_t row = frame->row[node];
    out->component = jui_component_slot_id(&engine->tables, row);
    out->catalog = jui_component_catalog(&engine->tables, row);
    out->kind = jui_component_kind(&engine->tables, row);
    out->parent = frame->parent[node];
    out->first = frame->first[node];
    out->count = frame->count[node];
    out->data = frame->context[node];
    out->item = frame->index[node];
    out->mounted = mounted(frame, node);
    return true;
}

static const JuiBasicProperty *basic_property(uint32_t kind, JuiBytes name) {
    const JuiBasicType *type = kind < jui_basic_kind_count ? &jui_basic_types[kind] : 0;
    for (uint32_t i = 0; type != 0 && i < type->property_count; i++) {
        const char *text = type->properties[i].name;
        if (strncmp(text, (const char *)name.bytes, name.length) == 0 && text[name.length] == 0) {
            return &type->properties[i];
        }
    }
    return 0;
}

static bool basic_row(const JuiEngine *engine, uint32_t node) {
    return jui_component_catalog(&engine->tables, engine->frame.row[node]) == jui_catalog_basic;
}

static uint32_t field_of(const JuiEngine *engine, uint32_t node, const JuiWalkProperty *property) {
    if (!walkable(engine, node)) {
        return sdk_slot_count;
    }
    if (basic_row(engine, node)) {
        return parts_slot_named(jui_component_kind(&engine->tables, engine->frame.row[node]), property->name);
    }
    return property->key < sdk_slot_count ? property->key : sdk_slot_count;
}

static uint32_t text_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static uint32_t whole_choice(JuiValue value, uint32_t count) {
    double number = value.type == jui_type_number ? jui_number_to_double(value.number) : 0;
    for (uint32_t choice = 1; choice <= count; choice++) {
        if (number == (double)choice) {
            return choice;
        }
    }
    return 0;
}

static JuiBytes field_program(const JuiEngine *engine, uint32_t node, uint32_t field) {
    JuiBytes none = {0, 0};
    return walkable(engine, node) && field < sdk_slot_count ? jui_component_field(&engine->tables, engine->frame.row[node], field) : none;
}

bool jui_walk_binding(const JuiEngine *engine, uint32_t node, const JuiWalkProperty *property, JuiBytes *path) {
    JuiBytes program = field_program(engine, node, field_of(engine, node, property));
    RecordsOp first;
    RecordsOp second;
    uint32_t position = 0;
    if (program.length == 0 || !records_program_op(program.bytes, program.length, 0, &first)) {
        return false;
    }
    bool single = first.code == records_op_path && !records_program_op(program.bytes, program.length, 1, &second);
    return single && jui_expr_next_path(program, &position, path);
}

static uint32_t open_slots(const JuiEngine *engine) {
    uint32_t open = 0;
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bool remote = engine->catalog_of[slot] == jui_catalog_basic || engine->catalog_of[slot] == jui_catalog_count;
        open |= remote ? 1u << slot : 0;
    }
    return open;
}

static void choice_name(const JuiEngine *engine, uint32_t node, JuiBytes name, JuiValue *value) {
    const JuiBasicProperty *property = basic_property(jui_component_kind(&engine->tables, engine->frame.row[node]), name);
    uint32_t choice = property != 0 ? whole_choice(*value, property->value_count) : 0;
    if (choice == 0) {
        return;
    }
    const char *text = property->values[choice - 1];
    memset(value, 0, sizeof *value);
    value->type = jui_type_string;
    value->text.bytes = (const uint8_t *)text;
    value->text.length = text_length(text);
}

static bool routed(JuiEngine *engine, uint32_t node, JuiBytes program, JuiValue *value) {
    memset(value, 0, sizeof *value);
    if (program.length == 0) {
        return false;
    }
    const JuiFrame *frame = &engine->frame;
    uint32_t item = frame->index[node];
    JuiExprInput input = {program, &engine->data, frame->context[node], item == jui_row_none ? 0 : item};
    JuiRoute route = {jui_component_surface(&engine->tables, frame->row[node]), RECORDS_NONE, 0, false, true, false, 0, open_slots(engine)};
    return jui_eval_route(&engine->expr, input, &route, value).state == jui_routed_value;
}

bool jui_walk_value(JuiEngine *engine, uint32_t node, const JuiWalkProperty *property, JuiValue *value) {
    JuiBytes program = field_program(engine, node, field_of(engine, node, property));
    if (!routed(engine, node, program, value)) {
        return false;
    }
    if (basic_row(engine, node)) {
        choice_name(engine, node, property->name, value);
    }
    return true;
}
