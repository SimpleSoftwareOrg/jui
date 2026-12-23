#include "item_keys.h"
#include "parts.h"

#include "core/components/basic/basic.h"

enum {
    code_space = ' ',
    code_a = 'a',
    upper_a = 'A',
    code_left = records_key_named_base + records_named_arrow_left,
    code_right = records_key_named_base + records_named_arrow_right,
    code_up = records_key_named_base + records_named_arrow_up,
    code_down = records_key_named_base + records_named_arrow_down,
    code_home = records_key_named_base + records_named_home,
    code_end = records_key_named_base + records_named_end,
    command_bits = records_modifier_control | records_modifier_meta
};

void collection_register(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    if (!basic || jui_component_kind(&engine->tables, row) != jui_basic_list || jui_component_field(&engine->tables, row, parts_list_selection).length == 0) {
        return;
    }
    uint32_t flags = sdk_number(node, parts_list_selection_mode) == parts_mode_multiple ? sdk_selection_multiple : 0;
    sdk_selection(node, parts_list_selection, flags);
}

static bool multiple(const JuiEngine *engine, uint32_t container) {
    uint32_t mark = jui_frame_selection_of(&engine->frame, container);
    return mark != jui_row_none && (engine->frame.selections[mark].flags & sdk_selection_multiple) != 0;
}

bool collection_press(JuiEngine *engine, const JuiTarget *target, uint32_t anchor) {
    if (jui_frame_selection_container(engine, target->node) == jui_row_none) {
        return false;
    }
    engine->focus.anchor = anchor != jui_row_none ? anchor : engine->frame.index[target->node];
    return true;
}

void collection_release(JuiEngine *engine, const JuiTarget *target, uint32_t modifiers) {
    uint32_t container = jui_frame_selection_container(engine, target->node);
    if (container == jui_row_none) {
        return;
    }
    uint32_t how = (modifiers & command_bits) != 0 ? sdk_select_toggle : sdk_select_only;
    how = (modifiers & records_modifier_shift) != 0 ? sdk_select_range : how;
    uint32_t changed = sdk_select(container, engine->frame.index[target->node], how);
    (void)changed;
}

bool collection_hold(JuiEngine *engine, const JuiTarget *target) {
    uint32_t container = jui_frame_selection_container(engine, target->node);
    if (container == jui_row_none || !multiple(engine, container)) {
        return false;
    }
    uint32_t changed = sdk_select(container, engine->frame.index[target->node], sdk_select_toggle);
    (void)changed;
    return true;
}

static bool across(const JuiEngine *engine, uint32_t container) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, container);
    return scroll != 0 && scroll->axis == sdk_axis_horizontal;
}

static uint32_t destination(const JuiEngine *engine, uint32_t container, uint32_t code, uint32_t item) {
    bool horizontal = across(engine, container);
    uint32_t count = jui_frame_selection_items(engine, container);
    if (code == (horizontal ? code_left : code_up)) {
        return item > 0 ? item - 1 : item;
    }
    if (code == (horizontal ? code_right : code_down)) {
        return item + 1 < count ? item + 1 : item;
    }
    if (code == code_home || code == code_end) {
        return code == code_home ? 0 : count - 1;
    }
    return jui_row_none;
}

static uint32_t built_item(const JuiFrame *frame, uint32_t container, uint32_t item) {
    for (uint32_t i = 0; i < frame->count[container]; i++) {
        if (frame->index[frame->first[container] + i] == item) {
            return frame->first[container] + i;
        }
    }
    return jui_row_none;
}

static uint32_t target_of_node(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].node == node) {
            return i;
        }
    }
    return jui_row_none;
}

static void scroll_to_item(JuiEngine *engine, uint32_t container, uint32_t item) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[container], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return;
    }
    ItemSource source = item_source(engine, container, template_slot, path);
    if (source.row == jui_row_none) {
        return;
    }
    engine->focus.row = source.row;
    engine->focus.item = item_key(engine, &source, item);
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, container);
    uint32_t offset = item * jui_component_extent(&engine->tables, source.row);
    uint32_t limit = scroll != 0 ? jui_scroll_limit(scroll) : offset;
    jui_frame_scroll_to(engine, container, offset < limit ? offset : limit);
}

static void focus_item(JuiEngine *engine, uint32_t container, uint32_t item) {
    JuiFrame *frame = &engine->frame;
    uint32_t node = built_item(frame, container, item);
    uint32_t target = node != jui_row_none ? target_of_node(frame, node) : jui_row_none;
    if (target == jui_row_none) {
        scroll_to_item(engine, container, item);
        return;
    }
    engine->focus.row = frame->targets[target].row;
    engine->focus.item = frame->targets[target].item;
    scroll_reveal(engine, target);
}

static void move_to(JuiEngine *engine, uint32_t container, uint32_t item, uint32_t modifiers) {
    focus_item(engine, container, item);
    if ((modifiers & command_bits) != 0) {
        return;
    }
    uint32_t how = (modifiers & records_modifier_shift) != 0 ? sdk_select_range : sdk_select_only;
    uint32_t changed = sdk_select(container, item, how);
    (void)changed;
}

static bool command(JuiEngine *engine, uint32_t container, uint32_t item, const RecordsKey *key) {
    bool many = multiple(engine, container);
    if (key->code == code_space) {
        uint32_t how = many ? sdk_select_toggle : sdk_select_only;
        uint32_t changed = sdk_select(container, item, (key->modifiers & records_modifier_shift) != 0 ? sdk_select_range : how);
        (void)changed;
        return true;
    }
    bool letter = key->code == code_a || key->code == upper_a;
    if (!many || !letter || (key->modifiers & command_bits) == 0) {
        return false;
    }
    uint32_t changed = sdk_select(container, item, sdk_select_all);
    (void)changed;
    return true;
}

bool collection_key(JuiEngine *engine, const RecordsKey *key) {
    jui_frame_enter(engine);
    uint32_t index = parts_focused_target(engine);
    uint32_t container = index != jui_row_none ? jui_frame_selection_container(engine, engine->frame.targets[index].node) : jui_row_none;
    if (container == jui_row_none) {
        return false;
    }
    engine->focus.keyboard = true;
    uint32_t item = engine->frame.index[engine->frame.targets[index].node];
    uint32_t next = destination(engine, container, key->code, item);
    if (next == jui_row_none) {
        return command(engine, container, item, key);
    }
    move_to(engine, container, next, key->modifiers);
    return true;
}

bool collection_tab_stop(const JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->targets[index].node;
    uint32_t container = jui_frame_selection_container(engine, node);
    if (target_of_node(frame, node) != index) {
        return false;
    }
    if (container == jui_row_none) {
        return true;
    }
    uint32_t focused = parts_focused_target(engine);
    bool inside = focused != jui_row_none && jui_frame_selection_container(engine, frame->targets[focused].node) == container;
    return inside ? frame->targets[focused].node == node : node == frame->first[container];
}
