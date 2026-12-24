#include <string.h>

#include "context.h"
#include "edit.h"

#include "core/host/host.h"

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

static bool flat_item(SdkNode node, uint32_t slot, uint32_t index, JuiValue *item) {
    if (!context_node(node) || slot >= sdk_slot_count) {
        return false;
    }
    JuiExprInput input = context_slot_input(node, slot);
    return jui_expr_flat_item(&context_engine()->expr, &input, index, item);
}

uint32_t sdk_list_count(SdkNode node, uint32_t slot) {
    if (!context_node(node) || slot >= sdk_slot_count) {
        return 0;
    }
    uint32_t flat = jui_expr_flat_count(context_slot_input(node, slot).program);
    return flat > 0 ? flat : count_of(context_eval(node, slot));
}

uint32_t sdk_list_known(SdkNode node, uint32_t slot) {
    if (!context_node(node) || slot >= sdk_slot_count) {
        return 0;
    }
    if (jui_expr_flat_count(context_slot_input(node, slot).program) > 0) {
        return 1;
    }
    uint32_t type = context_eval(node, slot).type;
    return type == jui_type_list || type == jui_type_node ? 1 : 0;
}

int32_t sdk_list_value(SdkNode node, uint32_t slot, uint32_t index) {
    JuiValue item;
    if (flat_item(node, slot, index, &item)) {
        return jui_expr_integer(item);
    }
    return slot < sdk_slot_count ? jui_expr_integer(item_of(context_eval(node, slot), index)) : 0;
}

static JuiBytes text_of(JuiValue item) {
    JuiBytes text = {0, 0};
    if (jui_expr_text(&context_engine()->expr, item, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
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
        return text_of(value);
    }
    JuiEngine *engine = context_engine();
    JuiValue list = context_eval(node, slot);
    if (list.type == jui_type_node) {
        uint32_t element = jui_data_item(&engine->data, list.node, index);
        return jui_data_kind(&engine->data, element) == jui_kind_string ? jui_data_text(&engine->data, element) : text;
    }
    return list.type == jui_type_list ? text_of(jui_expr_item(&engine->expr, &engine->data, list, index)) : text;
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
