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

void jui_expr_item_raw(const JuiExprStore *store, const JuiValue *list, uint32_t index, JuiValue *item) {
    if (list->type == jui_type_list && index < list->count) {
        *item = store->expr->members[list->first + index];
    } else if (list->type == jui_type_node && jui_data_kind(store->data, list->node) == jui_kind_array) {
        value_of_node(store->data, jui_data_item(store->data, list->node, index), item);
    } else {
        value_blank(jui_type_absent, item);
    }
}

static bool same_key(JuiBytes text, JuiBytes key) {
    return text.length == key.length && (key.length == 0 || memcmp(text.bytes, key.bytes, key.length) == 0);
}

void jui_expr_at(const JuiData *data, uint32_t node, JuiValue *value) {
    if (node == jui_data_none) {
        value_blank(jui_type_absent, value);
    } else {
        value_of_node(data, node, value);
    }
}

void jui_expr_key_raw(const JuiExprStore *store, const JuiValue *object, const JuiBytes *key, JuiValue *value) {
    JuiType type = object->type;
    uint32_t first = object->first;
    uint32_t count = object->count;
    uint32_t node = object->node;
    for (uint32_t i = 0; type == jui_type_object && i + 1 < count; i += pair_width) {
        const JuiValue *name = &store->expr->members[first + i];
        if (name->type == jui_type_string && same_key(name->text, *key)) {
            *value = store->expr->members[first + i + 1];
            return;
        }
    }
    if (type == jui_type_node && jui_data_kind(store->data, node) == jui_kind_object) {
        value_of_node(store->data, jui_data_find(store->data, node, *key), value);
    } else {
        value_blank(jui_type_absent, value);
    }
}
