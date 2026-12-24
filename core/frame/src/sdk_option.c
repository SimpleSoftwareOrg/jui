#include "core/frame/acts.h"
#include "items.h"

#include <string.h>

enum { option_text_cap = 128 };

typedef struct {
    uint8_t bytes[option_text_cap];
    uint32_t length;
} OptionText;

typedef struct {
    LocalBatch batch;
    ItemPath path;
} ListBatch;

uint32_t sdk_option(uint32_t slot, uint32_t index, uint32_t field) {
    return (slot & sdk_option_slot_mask) | ((field + 1) & sdk_option_field_mask) << sdk_option_field_shift | index << sdk_option_index_shift;
}

uint32_t sdk_option_count(SdkNode node, uint32_t slot) {
    return context_node(node) ? jui_expr_length(&context_engine()->data, context_eval(node, slot)) : 0;
}

uint32_t sdk_text_hash(SdkNode node, uint32_t slot) {
    return jui_bytes_hash(context_text(node, slot));
}

static bool keep_option(SdkNode node, uint32_t option, OptionText *chosen) {
    JuiBytes text = context_text(node, option);
    if (text.length > sizeof chosen->bytes) {
        return false;
    }
    chosen->length = text.length;
    if (text.length > 0) {
        memcpy(chosen->bytes, text.bytes, text.length);
    }
    return true;
}

static uint32_t chosen_in(SdkNode node, uint32_t slot, const OptionText *chosen) {
    return items_find(context_eval(node, slot), (JuiBytes){chosen->bytes, chosen->length});
}

uint32_t sdk_list_contains(SdkNode node, uint32_t slot, uint32_t option) {
    OptionText chosen;
    return context_node(node) && keep_option(node, option, &chosen) && chosen_in(node, slot, &chosen) != jui_row_none ? 1 : 0;
}

static void put_text(LocalBatch *batch, JuiBytes path, JuiBytes text) {
    LocalValue value = {records_value_string, 0, text};
    context_batch_put(batch, path, &value);
}

static void put_array(ListBatch *list) {
    LocalValue value = {records_value_array, 0, {0, 0}};
    context_batch_put(&list->batch, items_array(&list->path), &value);
}

static bool list_open(ListBatch *list, SdkNode node, uint32_t target) {
    JuiBytes base = {0, 0};
    if (!context_target_path(node, target, &base) || !items_open(&list->path, base)) {
        return false;
    }
    context_batch_open(&list->batch, node);
    return true;
}

static void rewrite_without(ListBatch *list, JuiValue items, uint32_t skip) {
    uint32_t count = jui_expr_length(&context_engine()->data, items);
    put_array(list);
    for (uint32_t i = 0, kept = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        if (i != skip && items_text(items, i, &text)) {
            put_text(&list->batch, items_path(&list->path, kept), text);
            kept++;
        }
    }
}

static void list_write(SdkNode owner, uint32_t target, const OptionText *chosen, bool exclusive) {
    ListBatch list;
    if (!list_open(&list, owner, target)) {
        return;
    }
    uint32_t found = exclusive ? jui_row_none : chosen_in(owner, target, chosen);
    if (found != jui_row_none) {
        rewrite_without(&list, context_eval(owner, target), found);
    } else {
        if (exclusive) {
            put_array(&list);
        }
        JuiBytes value = {chosen->bytes, chosen->length};
        put_text(&list.batch, items_path(&list.path, exclusive ? 0 : sdk_option_count(owner, target)), value);
    }
    context_batch_apply(&list.batch);
}

void sdk_list_toggle(SdkNode node, uint32_t slot, uint32_t option, uint32_t exclusive) {
    OptionText chosen;
    if (context_node(node) && keep_option(node, option, &chosen)) {
        list_write(node, slot, &chosen, exclusive != 0);
    }
}

static bool keep_item(SdkNode item, SdkNode owner, uint32_t source, OptionText *chosen) {
    return context_node(item) && context_node(owner) && keep_option(item, source, chosen);
}

uint32_t sdk_list_has(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    OptionText chosen;
    return keep_item(item, owner, source, &chosen) && chosen_in(owner, target, &chosen) != jui_row_none ? 1 : 0;
}

void sdk_list_flip(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    OptionText chosen;
    if (!jui_act_refused(context_engine(), item, false) && keep_item(item, owner, source, &chosen)) {
        list_write(owner, target, &chosen, false);
    }
}

void sdk_list_pick(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    OptionText chosen;
    if (!jui_act_refused(context_engine(), item, false) && keep_item(item, owner, source, &chosen)) {
        list_write(owner, target, &chosen, true);
    }
}

void sdk_write_text(SdkNode node, uint32_t target, uint32_t source) {
    JuiBytes path = {0, 0};
    if ((target & sdk_option_slot_mask) == sdk_ref_local) {
        if (context_node(node) && !context_local_put(node, context_text(node, source))) {
            context_engine()->frame.refused++;
        }
        return;
    }
    if (context_target_path(node, target, &path)) {
        LocalValue value = {records_value_string, 0, context_text(node, source)};
        context_write(node, path, &value);
    }
}

void sdk_list_push(SdkNode node, uint32_t target, uint32_t source) {
    ListBatch list;
    if (!list_open(&list, node, target)) {
        return;
    }
    uint32_t count = sdk_option_count(node, target);
    if (count == 0) {
        put_array(&list);
    }
    put_text(&list.batch, items_path(&list.path, count), context_text(node, source));
    context_batch_apply(&list.batch);
}

uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into) {
    ListBatch list;
    JuiBytes destination = {0, 0};
    JuiBytes last = {0, 0};
    uint32_t count = sdk_option_count(node, target);
    if (count == 0 || !context_target_path(node, into, &destination) || !list_open(&list, node, target)) {
        return 0;
    }
    JuiValue items = context_eval(node, target);
    if (!items_text(items, count - 1, &last)) {
        return 0;
    }
    put_text(&list.batch, destination, last);
    rewrite_without(&list, items, count - 1);
    context_batch_apply(&list.batch);
    return 1;
}
