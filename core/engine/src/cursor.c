#include "parts.h"

static const uint8_t role_cursors[] = {
    [sdk_role_textbox] = jui_cursor_text,       [sdk_role_date_time] = jui_cursor_text,        [sdk_role_button] = jui_cursor_pointer,
    [sdk_role_link] = jui_cursor_pointer,       [sdk_role_checkbox] = jui_cursor_pointer,      [sdk_role_radio] = jui_cursor_pointer,
    [sdk_role_switch] = jui_cursor_pointer,     [sdk_role_tab] = jui_cursor_pointer,           [sdk_role_menuitem] = jui_cursor_pointer,
    [sdk_role_option] = jui_cursor_pointer,     [sdk_role_treeitem] = jui_cursor_pointer,      [sdk_role_combobox] = jui_cursor_pointer,
    [sdk_role_slider] = jui_cursor_pointer,     [sdk_role_columnheader] = jui_cursor_pointer,
};

static uint32_t role_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node) {
            return (frame->a11y[i].flags & (sdk_a11y_read_only | sdk_a11y_disabled)) != 0 ? sdk_role_none : frame->a11y[i].role;
        }
    }
    return sdk_role_none;
}

bool parts_edits_text(const JuiFrame *frame, uint32_t node) {
    return (frame->text_editors[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

static uint32_t of_role(uint32_t role) {
    return role < sizeof role_cursors ? role_cursors[role] : jui_cursor_default;
}

static uint32_t said_by_part(const JuiFrame *frame, uint32_t node, uint32_t role) {
    uint32_t said = frame->marks.pointed_node == node ? frame->marks.pointed_cursor : jui_pointed_by_role;
    if (said == jui_pointed_by_role) {
        return of_role(role);
    }
    if (said == jui_pointed_text) {
        return jui_cursor_text;
    }
    return said == jui_pointed_press ? jui_cursor_pointer : jui_cursor_default;
}

uint32_t jui_engine_cursor(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    const JuiPress *press = &engine->press;
    JuiPlace place = press->captured ? press->place : (JuiPlace){engine->focus.hover_row, engine->focus.hover_item};
    uint32_t index = parts_target_of(frame, place.row, place.item);
    if (index == jui_row_none) {
        return jui_cursor_default;
    }
    uint32_t node = frame->targets[index].node;
    if (parts_edits_text(frame, node)) {
        return jui_cursor_text;
    }
    uint32_t role = role_of(frame, node);
    bool parted = role == sdk_role_columnheader || role == sdk_role_group || role == sdk_role_log;
    if (parted && capture_over(engine, node)) {
        return role == sdk_role_columnheader ? jui_cursor_column_resize : jui_cursor_pointer;
    }
    return press->captured ? of_role(role) : said_by_part(frame, node, role);
}
