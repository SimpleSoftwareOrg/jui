#include <string.h>

#include "context.h"

static uint32_t count_of(JuiValue value) {
    if (value.type == jui_type_list) {
        return value.count;
    }
    return value.type == jui_type_node ? jui_data_count(&context_engine()->data, value.node) : 0;
}

static JuiValue item_of(JuiValue list, uint32_t index) {
    JuiEngine *engine = context_engine();
    JuiValue value;
    memset(&value, 0, sizeof value);
    if (list.type == jui_type_list && index < list.count && list.first + index < jui_expr_member_cap) {
        return engine->expr.members[list.first + index];
    }
    if (list.type == jui_type_node) {
        uint32_t item = jui_data_item(&engine->data, list.node, index);
        value.type = jui_data_kind(&engine->data, item) == jui_kind_number ? jui_type_number : jui_type_absent;
        value.number = jui_data_number(&engine->data, item);
    }
    return value;
}

uint32_t sdk_list_count(SdkNode node, uint32_t slot) {
    return slot < sdk_slot_count ? count_of(context_eval(node, slot)) : 0;
}

int32_t sdk_list_value(SdkNode node, uint32_t slot, uint32_t index) {
    return slot < sdk_slot_count ? jui_expr_integer(item_of(context_eval(node, slot), index)) : 0;
}
