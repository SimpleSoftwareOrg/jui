#include "items.h"

#include <string.h>

static const uint8_t digit_glyphs[] = "0123456789";

__attribute__((noinline)) uint32_t items_digits(uint8_t *out, uint64_t number) {
    uint32_t count = 1;
    for (uint64_t rest = number / items_decimal_base; rest > 0; rest /= items_decimal_base) {
        count++;
    }
    for (uint32_t i = count; i > 0; i--) {
        out[i - 1] = digit_glyphs[number % items_decimal_base];
        number /= items_decimal_base;
    }
    return count;
}

bool items_open(ItemPath *path, JuiBytes base) {
    if (base.length + 1 + items_digit_cap > sizeof path->bytes) {
        return false;
    }
    memcpy(path->bytes, base.bytes, base.length);
    path->bytes[base.length] = '/';
    path->base = base.length + 1;
    return true;
}

JuiBytes items_array(const ItemPath *path) {
    return (JuiBytes){path->bytes, path->base - 1};
}

JuiBytes items_path(ItemPath *path, uint32_t index) {
    uint32_t length = path->base + items_digits(path->bytes + path->base, index);
    return (JuiBytes){path->bytes, length};
}

__attribute__((minsize)) uint32_t items_count(const JuiValue *list) {
    if (list->type == jui_type_string) {
        return list->text.length > 0 ? 1 : 0;
    }
    return jui_expr_length_raw(&context_engine()->data, list);
}

__attribute__((minsize)) bool items_text(const JuiValue *list, uint32_t index, JuiBytes *text) {
    if (list->type == jui_type_string) {
        *text = list->text;
        return index == 0 && list->text.length > 0;
    }
    JuiEngine *engine = context_engine();
    JuiValue item;
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_item_raw(&store, list, index, &item);
    return jui_expr_text_raw(&engine->expr, &item, text) == jui_expr_ok;
}

uint32_t items_find(const JuiValue *list, JuiBytes wanted) {
    uint32_t count = items_count(list);
    for (uint32_t i = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        bool same = items_text(list, i, &text) && text.length == wanted.length;
        if (same && (text.length == 0 || memcmp(text.bytes, wanted.bytes, text.length) == 0)) {
            return i;
        }
    }
    return jui_row_none;
}

bool items_keep(SdkNode node, uint32_t option, ItemText *chosen) {
    JuiValue value;
    context_eval(node, option, &value);
    JuiBytes text = {0, 0};
    bool plain = value.type == jui_type_string || value.type == jui_type_number || value.type == jui_type_bool;
    if (!plain || jui_expr_text_raw(&context_engine()->expr, &value, &text) != jui_expr_ok || text.length > sizeof chosen->bytes) {
        return false;
    }
    chosen->length = text.length;
    if (text.length > 0) {
        memcpy(chosen->bytes, text.bytes, text.length);
    }
    return true;
}

uint32_t items_place(SdkNode node, uint32_t slot, const ItemText *chosen) {
    JuiValue list;
    context_eval(node, slot, &list);
    return items_find(&list, (JuiBytes){chosen->bytes, chosen->length});
}

void items_clear(LocalBatch *batch, const ItemPath *path) {
    LocalValue value = {records_value_array, 0, {0, 0}};
    context_batch_put(batch, items_array(path), &value);
}
