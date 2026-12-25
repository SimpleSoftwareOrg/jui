#include <string.h>

#include "edit.h"
#include "items.h"

#include "core/host/host.h"

enum {
    other_known = 2
};

static uint32_t count_of(const JuiValue *value) {
    if (value->type == jui_type_list) {
        return value->count;
    }
    return value->type == jui_type_node ? jui_data_count(&context_engine()->data, value->node) : 0;
}

static bool flat_item(SdkNode node, uint32_t slot, uint32_t index, JuiValue *item) {
    if (!context_node(node) || slot >= sdk_slot_count) {
        return false;
    }
    JuiExprInput input = context_slot_input(node, slot);
    return jui_expr_flat_item(&context_engine()->expr, &input, index, item);
}

uint32_t sdk_list_count(SdkNode node, uint32_t slot) {
    bool own = slot < sdk_slot_count;
    if (!context_node(node) || (!own && (slot & sdk_option_slot_mask) != sdk_ref_model)) {
        return 0;
    }
    uint32_t flat = own ? jui_expr_flat_count(context_slot_input(node, slot).program) : 0;
    if (flat > 0) {
        return flat;
    }
    JuiValue value;
    context_eval(node, slot, &value);
    return count_of(&value);
}

uint32_t sdk_list_known(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return 0;
    }
    if (slot < sdk_slot_count && jui_expr_flat_count(context_slot_input(node, slot).program) > 0) {
        return 1;
    }
    JuiValue value;
    context_eval(node, slot, &value);
    if (value.type == jui_type_list || value.type == jui_type_node) {
        return 1;
    }
    bool absent = value.type == jui_type_absent || (value.type == jui_type_null && value.node == jui_data_none);
    return absent ? 0 : other_known;
}

void items_value(SdkNode node, uint32_t slot, uint32_t index, JuiValue *item) {
    memset(item, 0, sizeof *item);
    if (!context_node(node) || slot >= sdk_slot_count || flat_item(node, slot, index, item)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiValue list;
    context_slot_value(node, slot, &list);
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_item_raw(&store, &list, index, item);
}

int32_t sdk_list_value(SdkNode node, uint32_t slot, uint32_t index) {
    JuiValue value;
    items_value(node, slot, index, &value);
    return jui_expr_integer_raw(&value);
}

int64_t sdk_list_wide(SdkNode node, uint32_t slot, uint32_t index) {
    JuiValue value;
    items_value(node, slot, index, &value);
    return jui_expr_whole_raw(&value);
}

static JuiBytes text_of(const JuiValue *item) {
    JuiBytes text = {0, 0};
    if (jui_expr_text_raw(&context_engine()->expr, item, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

static JuiBytes list_text(JuiEngine *engine, const JuiValue *list, uint32_t index) {
    JuiBytes text = {0, 0};
    if (list->type == jui_type_node) {
        uint32_t element = jui_data_item(&engine->data, list->node, index);
        return jui_data_kind(&engine->data, element) == jui_kind_string ? jui_data_text(&engine->data, element) : text;
    }
    if (list->type != jui_type_list) {
        return text;
    }
    JuiValue value;
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_item_raw(&store, list, index, &value);
    return text_of(&value);
}

static JuiBytes item_text(SdkNode node, uint32_t item) {
    JuiBytes text = {0, 0};
    JuiValue value;
    uint32_t slot = item >> sdk_pack_shift;
    uint32_t index = item & sdk_pack_mask;
    if (!context_node(node) || slot >= sdk_slot_count) {
        return text;
    }
    if (flat_item(node, slot, index, &value)) {
        return text_of(&value);
    }
    JuiValue list;
    context_eval(node, slot, &list);
    return list_text(context_engine(), &list, index);
}

static uint32_t text_style(uint32_t style) {
    return style < sdk_style_count ? style : sdk_style_body;
}

SdkSize sdk_item_size(SdkNode node, uint32_t item, uint32_t style) {
    return jui_host_text_size(item_text(node, item), text_style(style), sdk_pack_mask);
}

void sdk_item_draw(SdkNode node, uint32_t item, SdkPoint point, uint32_t style) {
    JuiBytes text = item_text(node, item);
    uint32_t width = style >> sdk_text_width_shift;
    style = text_style(style & sdk_pack_mask);
    JuiRect rect = {point, jui_host_text_size(text, style, sdk_pack_mask)};
    if (width > 0 && sdk_width(rect.size) > width) {
        text = edit_held(text, style, width);
        rect.size = jui_host_text_size(text, style, sdk_pack_mask);
    }
    if (text.length > 0) {
        context_draw(jui_draw_text, rect, style, text);
    }
}
