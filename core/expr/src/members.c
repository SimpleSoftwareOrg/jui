#include "format.h"

#include <string.h>

enum {
    pair_width = 2
};

uint32_t jui_expr_length_raw(const JuiData *data, const JuiValue *list) {
    if (list->type == jui_type_list) {
        return list->count;
    }
    bool array = list->type == jui_type_node && jui_data_kind(data, list->node) == jui_kind_array;
    return array ? jui_data_count(data, list->node) : 0;
}

JuiValue jui_expr_item_raw(const JuiExpr *expr, const JuiData *data, const JuiValue *list, uint32_t index) {
    if (list->type == jui_type_list && index < list->count) {
        return expr->members[list->first + index];
    }
    if (list->type == jui_type_node && jui_data_kind(data, list->node) == jui_kind_array) {
        return value_of_node(data, jui_data_item(data, list->node, index));
    }
    return value_blank(jui_type_absent);
}

static bool same_key(JuiBytes text, JuiBytes key) {
    return text.length == key.length && (key.length == 0 || memcmp(text.bytes, key.bytes, key.length) == 0);
}

JuiValue jui_expr_at(const JuiData *data, uint32_t node) {
    return node == jui_data_none ? value_blank(jui_type_absent) : value_of_node(data, node);
}

JuiValue jui_expr_key_raw(const JuiExpr *expr, const JuiData *data, const JuiValue *object, const JuiBytes *key) {
    for (uint32_t i = 0; object->type == jui_type_object && i + 1 < object->count; i += pair_width) {
        const JuiValue *name = &expr->members[object->first + i];
        if (name->type == jui_type_string && same_key(name->text, *key)) {
            return expr->members[object->first + i + 1];
        }
    }
    if (object->type == jui_type_node && jui_data_kind(data, object->node) == jui_kind_object) {
        return value_of_node(data, jui_data_find(data, object->node, *key));
    }
    return value_blank(jui_type_absent);
}
