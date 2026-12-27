#include "core/frame/acts.h"
#include "items.h"

typedef struct {
    LocalBatch batch;
    ItemPath path;
} ListBatch;

uint32_t sdk_option(uint32_t slot, uint32_t index, uint32_t field) {
    return (slot & sdk_option_slot_mask) | ((field + 1) & sdk_option_field_mask) << sdk_option_field_shift | index << sdk_option_index_shift;
}

uint32_t sdk_option_count(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return 0;
    }
    JuiValue items;
    context_eval(node, slot, &items);
    return jui_expr_length_raw(&context_engine()->data, &items);
}

uint32_t sdk_text_hash(SdkNode node, uint32_t slot) {
    return jui_bytes_hash(context_text(node, slot));
}

uint32_t sdk_list_contains(SdkNode node, uint32_t slot, uint32_t option) {
    ItemText chosen;
    return context_node(node) && items_keep(node, option, &chosen) && items_place(node, slot, &chosen) != jui_row_none ? 1 : 0;
}

static void put_text(LocalBatch *batch, JuiBytes path, JuiBytes text) {
    LocalValue value = {records_value_string, 0, text};
    context_batch_put(batch, path, &value);
}

static bool list_open(ListBatch *list, SdkNode node, uint32_t target) {
    JuiBytes base = {0, 0};
    if (!context_target_path(node, target, &base) || !items_open(&list->path, base)) {
        return false;
    }
    context_batch_open(&list->batch, node);
    return true;
}

static void rewrite_without(ListBatch *list, const JuiValue *items, uint32_t skip) {
    uint32_t count = jui_expr_length_raw(&context_engine()->data, items);
    items_clear(&list->batch, &list->path);
    for (uint32_t i = 0, kept = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        if (i != skip && items_text(items, i, &text)) {
            put_text(&list->batch, items_path(&list->path, kept), text);
            kept++;
        }
    }
}

static void list_write(SdkNode owner, uint32_t target, const ItemText *chosen, bool exclusive) {
    ListBatch list;
    if (!list_open(&list, owner, target)) {
        return;
    }
    uint32_t found = exclusive ? jui_row_none : items_place(owner, target, chosen);
    if (found != jui_row_none) {
        JuiValue items;
        context_eval(owner, target, &items);
        rewrite_without(&list, &items, found);
    } else {
        if (exclusive) {
            items_clear(&list.batch, &list.path);
        }
        JuiBytes value = {chosen->bytes, chosen->length};
        put_text(&list.batch, items_path(&list.path, exclusive ? 0 : sdk_option_count(owner, target)), value);
    }
    context_batch_apply(&list.batch);
}

void sdk_list_toggle(SdkNode node, uint32_t slot, uint32_t option, uint32_t exclusive) {
    ItemText chosen;
    if (context_node(node) && items_keep(node, option, &chosen)) {
        list_write(node, slot, &chosen, exclusive != 0);
    }
    context_clear_quiet();
}

static bool keep_item(SdkNode item, SdkNode owner, uint32_t source, ItemText *chosen) {
    return context_node(item) && context_node(owner) && items_keep(item, source, chosen);
}

uint32_t sdk_list_has(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    ItemText chosen;
    return keep_item(item, owner, source, &chosen) && items_place(owner, target, &chosen) != jui_row_none ? 1 : 0;
}

void sdk_list_flip(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    ItemText chosen;
    if (!jui_act_refused(context_engine(), item, false) && keep_item(item, owner, source, &chosen)) {
        list_write(owner, target, &chosen, false);
    }
    context_clear_quiet();
}

void sdk_list_pick(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    ItemText chosen;
    if (!jui_act_refused(context_engine(), item, false) && keep_item(item, owner, source, &chosen)) {
        list_write(owner, target, &chosen, true);
    }
    context_clear_quiet();
}

void sdk_write_text(SdkNode node, uint32_t target, uint32_t source) {
    JuiBytes path = {0, 0};
    if ((target & sdk_option_slot_mask) == sdk_ref_local) {
        if (context_node(node) && !context_local_put(node, context_text(node, source))) {
            context_engine()->frame.refused++;
        }
        context_clear_quiet();
        return;
    }
    if (context_target_path(node, target, &path)) {
        LocalValue value = {records_value_string, 0, context_text(node, source)};
        context_write(node, path, &value);
    }
    context_clear_quiet();
}

void sdk_list_push(SdkNode node, uint32_t target, uint32_t source) {
    ListBatch list;
    if (!list_open(&list, node, target)) {
        context_clear_quiet();
        return;
    }
    uint32_t count = sdk_option_count(node, target);
    if (count == 0) {
        items_clear(&list.batch, &list.path);
    }
    put_text(&list.batch, items_path(&list.path, count), context_text(node, source));
    context_batch_apply(&list.batch);
}

__attribute__((minsize)) uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into) {
    ListBatch list;
    JuiBytes destination = {0, 0};
    JuiBytes last = {0, 0};
    uint32_t count = sdk_option_count(node, target);
    if (count == 0 || !context_target_path(node, into, &destination) || !list_open(&list, node, target)) {
        context_clear_quiet();
        return 0;
    }
    JuiValue items;
    context_eval(node, target, &items);
    if (!items_text(&items, count - 1, &last)) {
        return 0;
    }
    put_text(&list.batch, destination, last);
    rewrite_without(&list, &items, count - 1);
    context_batch_apply(&list.batch);
    return 1;
}
