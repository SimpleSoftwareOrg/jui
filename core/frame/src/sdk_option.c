#include "items.h"

#include <string.h>

static const uint32_t fnv_basis = 2166136261u;

enum {
    fnv_prime = 16777619u,
    option_text_cap = 128
};

typedef struct {
    uint8_t bytes[option_text_cap];
    uint32_t length;
} OptionText;

static OptionText chosen;

uint32_t sdk_option(uint32_t slot, uint32_t index, uint32_t field) {
    return (slot & sdk_option_slot_mask) | ((field + 1) & sdk_option_field_mask) << sdk_option_field_shift | index << sdk_option_index_shift;
}

uint32_t sdk_option_count(SdkNode node, uint32_t slot) {
    return context_node(node) ? jui_expr_length(&context_engine()->data, context_eval(node, slot)) : 0;
}

static uint32_t hash_of(JuiBytes text) {
    uint32_t hash = fnv_basis;
    for (uint32_t i = 0; i < text.length; i++) {
        hash = (hash ^ text.bytes[i]) * fnv_prime;
    }
    return hash;
}

uint32_t sdk_text_hash(SdkNode node, uint32_t slot) {
    return hash_of(context_text(node, slot));
}

static bool keep_option(SdkNode node, uint32_t option) {
    JuiBytes text = context_text(node, option);
    if (text.length > sizeof chosen.bytes) {
        return false;
    }
    chosen.length = text.length;
    if (text.length > 0) {
        memcpy(chosen.bytes, text.bytes, text.length);
    }
    return true;
}

static uint32_t chosen_in(SdkNode node, uint32_t slot) {
    return items_find(context_eval(node, slot), (JuiBytes){chosen.bytes, chosen.length});
}

uint32_t sdk_list_contains(SdkNode node, uint32_t slot, uint32_t option) {
    return context_node(node) && keep_option(node, option) && chosen_in(node, slot) != jui_row_none ? 1 : 0;
}

static void put_text(LocalBatch *batch, JuiBytes path, JuiBytes text) {
    LocalValue value = {records_value_string, 0, text};
    context_batch_put(batch, path, &value);
}

static void put_array(LocalBatch *batch) {
    LocalValue value = {records_value_array, 0, {0, 0}};
    context_batch_put(batch, items_array(), &value);
}

static bool list_open(LocalBatch *batch, SdkNode node, uint32_t target) {
    JuiBytes base = {0, 0};
    if (!context_target_path(node, target, &base) || !items_open(base)) {
        return false;
    }
    context_batch_open(batch, node);
    return true;
}

static void rewrite_without(LocalBatch *batch, JuiValue list, uint32_t skip) {
    uint32_t count = jui_expr_length(&context_engine()->data, list);
    put_array(batch);
    for (uint32_t i = 0, kept = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        if (i != skip && items_text(list, i, &text)) {
            put_text(batch, items_path(kept), text);
            kept++;
        }
    }
}

static void list_write(SdkNode owner, uint32_t target, bool exclusive) {
    LocalBatch batch;
    if (!list_open(&batch, owner, target)) {
        return;
    }
    uint32_t found = exclusive ? jui_row_none : chosen_in(owner, target);
    if (found != jui_row_none) {
        rewrite_without(&batch, context_eval(owner, target), found);
    } else {
        if (exclusive) {
            put_array(&batch);
        }
        put_text(&batch, items_path(exclusive ? 0 : sdk_option_count(owner, target)), (JuiBytes){chosen.bytes, chosen.length});
    }
    context_batch_apply(&batch);
}

void sdk_list_toggle(SdkNode node, uint32_t slot, uint32_t option, uint32_t exclusive) {
    if (context_node(node) && keep_option(node, option)) {
        list_write(node, slot, exclusive != 0);
    }
}

static bool keep_item(SdkNode item, SdkNode owner, uint32_t source) {
    return context_node(item) && context_node(owner) && keep_option(item, source);
}

uint32_t sdk_list_has(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    return keep_item(item, owner, source) && chosen_in(owner, target) != jui_row_none ? 1 : 0;
}

void sdk_list_flip(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    if (keep_item(item, owner, source)) {
        list_write(owner, target, false);
    }
}

void sdk_list_pick(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    if (keep_item(item, owner, source)) {
        list_write(owner, target, true);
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
    LocalBatch batch;
    if (!list_open(&batch, node, target)) {
        return;
    }
    uint32_t count = sdk_option_count(node, target);
    if (count == 0) {
        put_array(&batch);
    }
    put_text(&batch, items_path(count), context_text(node, source));
    context_batch_apply(&batch);
}

uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into) {
    LocalBatch batch;
    JuiBytes destination = {0, 0};
    JuiBytes last = {0, 0};
    uint32_t count = sdk_option_count(node, target);
    if (count == 0 || !context_target_path(node, into, &destination) || !list_open(&batch, node, target)) {
        return 0;
    }
    JuiValue list = context_eval(node, target);
    if (!items_text(list, count - 1, &last)) {
        return 0;
    }
    put_text(&batch, destination, last);
    rewrite_without(&batch, list, count - 1);
    context_batch_apply(&batch);
    return 1;
}
