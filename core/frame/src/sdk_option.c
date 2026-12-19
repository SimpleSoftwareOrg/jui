#include "context.h"

#include <string.h>

static const uint32_t fnv_basis = 2166136261u;
static const uint8_t digit_glyphs[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};

enum {
    fnv_prime = 16777619u,
    option_text_cap = 128,
    path_cap = 160,
    decimal_base = 10,
    digit_cap = 10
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

static bool keep_option(SdkNode node, uint32_t option, OptionText *out) {
    JuiBytes text = context_text(node, option);
    out->length = text.length;
    if (text.length > sizeof out->bytes) {
        return false;
    }
    if (text.length > 0) {
        memcpy(out->bytes, text.bytes, text.length);
    }
    return true;
}

static bool item_is(JuiEngine *engine, JuiValue list, uint32_t index, const OptionText *option) {
    JuiBytes text = {0, 0};
    JuiValue item = jui_expr_item(&engine->expr, &engine->data, list, index);
    if (jui_expr_text(&engine->expr, item, &text) != jui_expr_ok || text.length != option->length) {
        return false;
    }
    return text.length == 0 || memcmp(text.bytes, option->bytes, text.length) == 0;
}

static uint32_t position_of(SdkNode node, uint32_t slot, const OptionText *option) {
    JuiEngine *engine = context_engine();
    JuiValue list = context_eval(node, slot);
    uint32_t count = jui_expr_length(&engine->data, list);
    for (uint32_t i = 0; i < count; i++) {
        if (item_is(engine, list, i, option)) {
            return i;
        }
    }
    return jui_row_none;
}

uint32_t sdk_list_contains(SdkNode node, uint32_t slot, uint32_t option) {
    if (!context_node(node) || !keep_option(node, option, &chosen)) {
        return 0;
    }
    return position_of(node, slot, &chosen) != jui_row_none ? 1 : 0;
}

typedef struct {
    uint8_t bytes[path_cap];
    uint32_t base;
} ItemPath;

static ItemPath item_path;

static bool path_open(ItemPath *path, JuiBytes base) {
    if (base.length + 1 + digit_cap > sizeof path->bytes) {
        return false;
    }
    memcpy(path->bytes, base.bytes, base.length);
    path->bytes[base.length] = '/';
    path->base = base.length + 1;
    return true;
}

static JuiBytes path_at(ItemPath *path, uint32_t index) {
    uint8_t digits[digit_cap];
    uint32_t count = 0;
    do {
        digits[count] = digit_glyphs[index % decimal_base];
        index /= decimal_base;
        count++;
    } while (index > 0 && count < digit_cap);
    for (uint32_t i = 0; i < count; i++) {
        path->bytes[path->base + i] = digits[count - 1 - i];
    }
    JuiBytes bytes = {path->bytes, path->base + count};
    return bytes;
}

static void put_text(LocalBatch *batch, JuiBytes path, JuiBytes text) {
    LocalValue value = {records_value_string, 0, text};
    context_batch_put(batch, path, &value);
}

static void put_array(LocalBatch *batch, JuiBytes path) {
    LocalValue value = {records_value_array, 0, {0, 0}};
    context_batch_put(batch, path, &value);
}

static void rewrite_without(LocalBatch *batch, ItemPath *path, JuiValue list, uint32_t skip) {
    JuiEngine *engine = context_engine();
    uint32_t count = jui_expr_length(&engine->data, list);
    for (uint32_t i = 0, kept = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        JuiValue item = jui_expr_item(&engine->expr, &engine->data, list, i);
        if (i != skip && jui_expr_text(&engine->expr, item, &text) == jui_expr_ok) {
            put_text(batch, path_at(path, kept), text);
            kept++;
        }
    }
}

static void toggle_writes(LocalBatch *batch, ItemPath *path, SdkNode node, uint32_t slot) {
    uint32_t found = position_of(node, slot, &chosen);
    JuiBytes text = {chosen.bytes, chosen.length};
    if (found == jui_row_none) {
        put_text(batch, path_at(path, sdk_option_count(node, slot)), text);
        return;
    }
    JuiBytes base = {path->bytes, path->base - 1};
    put_array(batch, base);
    rewrite_without(batch, path, context_eval(node, slot), found);
}

static void list_write(SdkNode owner, uint32_t target, bool exclusive) {
    ItemPath *path = &item_path;
    JuiBytes base = {0, 0};
    if (!context_target_path(owner, target, &base) || !path_open(path, base)) {
        return;
    }
    LocalBatch batch;
    context_batch_open(&batch, owner);
    if (exclusive) {
        JuiBytes text = {chosen.bytes, chosen.length};
        put_array(&batch, base);
        put_text(&batch, path_at(path, 0), text);
    } else {
        toggle_writes(&batch, path, owner, target);
    }
    context_batch_apply(&batch);
}

void sdk_list_toggle(SdkNode node, uint32_t slot, uint32_t option, uint32_t exclusive) {
    if (context_node(node) && keep_option(node, option, &chosen)) {
        list_write(node, slot, exclusive != 0);
    }
}

static bool keep_item(SdkNode item, SdkNode owner, uint32_t source) {
    return context_node(item) && context_node(owner) && keep_option(item, source, &chosen);
}

uint32_t sdk_list_has(SdkNode item, SdkNode owner, uint32_t target, uint32_t source) {
    return keep_item(item, owner, source) && position_of(owner, target, &chosen) != jui_row_none ? 1 : 0;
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

uint32_t sdk_check_failed(SdkNode node, uint32_t slot) {
    uint32_t count = sdk_option_count(node, slot);
    for (uint32_t i = 0; i < count; i++) {
        JuiValue condition = context_eval(node, sdk_option(slot, i, sdk_option_condition));
        if (!jui_eval_boolean(&context_engine()->expr, &context_engine()->data, condition)) {
            return i + 1;
        }
    }
    return 0;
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
    ItemPath *path = &item_path;
    JuiBytes base = {0, 0};
    if (!context_target_path(node, target, &base) || !path_open(path, base)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiValue list = context_eval(node, target);
    uint32_t count = jui_expr_length(&engine->data, list);
    LocalBatch batch;
    context_batch_open(&batch, node);
    if (count == 0) {
        put_array(&batch, base);
    }
    put_text(&batch, path_at(path, count), context_text(node, source));
    context_batch_apply(&batch);
}

static uint32_t last_item(JuiValue list, JuiBytes *text) {
    JuiEngine *engine = context_engine();
    uint32_t count = jui_expr_length(&engine->data, list);
    if (count == 0 || jui_expr_text(&engine->expr, jui_expr_item(&engine->expr, &engine->data, list, count - 1), text) != jui_expr_ok) {
        return 0;
    }
    return count;
}

uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into) {
    ItemPath *path = &item_path;
    JuiBytes base = {0, 0};
    JuiBytes destination = {0, 0};
    JuiBytes last = {0, 0};
    bool paths = context_target_path(node, target, &base) && context_target_path(node, into, &destination) && path_open(path, base);
    JuiValue list = context_eval(node, target);
    uint32_t count = paths ? last_item(list, &last) : 0;
    if (count == 0) {
        return 0;
    }
    LocalBatch batch;
    context_batch_open(&batch, node);
    put_text(&batch, destination, last);
    put_array(&batch, base);
    rewrite_without(&batch, path, list, count - 1);
    context_batch_apply(&batch);
    return 1;
}
