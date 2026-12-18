#include "context.h"

#include <string.h>

uint32_t sdk_child_count(SdkNode node) {
    return context_node(node) ? context_engine()->frame.count[node] : 0;
}

SdkNode sdk_child(SdkNode node, uint32_t index) {
    if (!context_node(node) || index >= context_engine()->frame.count[node]) {
        return sdk_node_none;
    }
    return context_engine()->frame.first[node] + index;
}

uint32_t sdk_kind(SdkNode node) {
    return context_node(node) ? jui_component_kind(&context_engine()->tables, context_engine()->frame.row[node]) : 0;
}

int32_t sdk_number(SdkNode node, uint32_t slot) {
    return jui_expr_integer(context_eval(node, slot));
}

static uint32_t bound_list(SdkNode node) {
    JuiEngine *engine = context_engine();
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return jui_data_none;
    }
    return jui_data_find(&engine->data, engine->frame.context[node], path);
}

uint32_t sdk_data_count(SdkNode node) {
    return context_node(node) ? jui_data_count(&context_engine()->data, bound_list(node)) : 0;
}

int32_t sdk_data_value(SdkNode node, uint32_t index) {
    if (!context_node(node)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t item = jui_data_item(&engine->data, bound_list(node), index);
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_data_kind(&engine->data, item) == jui_kind_number ? jui_type_number : jui_type_absent;
    value.number = jui_data_number(&engine->data, item);
    return jui_expr_integer(value);
}

uint32_t sdk_state(SdkNode node) {
    return context_node(node) ? jui_component_state(&context_engine()->tables, context_engine()->frame.row[node]) : 0;
}

void sdk_set_state(SdkNode node, uint32_t value) {
    if (context_node(node)) {
        jui_component_set_state(&context_engine()->tables, context_engine()->frame.row[node], value);
    }
}
