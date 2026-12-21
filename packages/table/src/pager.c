#include "parts.h"

enum {
    default_page_size = 10,
    pager_slots = 7,
    pager_near = 3,
    pager_gap = 65535,
    icon_back = 2,
    icon_forward = 3,
    icon_gap = 28,
    icon_down = 27,
    changer_total = 50,
    changer_cells = 2,
    size_choices = 4
};

static const uint32_t sizes[size_choices] = {10, 20, 50, 100};
static const char pager_name[] = "Pagination";
static const char word_page[] = "Page ";
static const char word_of[] = " of ";
static const char word_per_page[] = ", per page ";

static uint32_t page_size(SdkNode node) {
    int32_t size = sdk_number(node, table_data_pager_page_size);
    return size > 0 ? (uint32_t)size : default_page_size;
}

static uint32_t page_count(SdkNode node) {
    int32_t total = sdk_number(node, table_data_pager_total);
    uint32_t rows = total > 0 ? (uint32_t)total : 0;
    return table_more((rows + page_size(node) - 1) / page_size(node), 1);
}

static uint32_t current_page(SdkNode node) {
    int32_t page = sdk_number(node, table_data_pager_page);
    return table_less(page > 0 ? (uint32_t)page : 0, page_count(node) - 1);
}

static bool changer(SdkNode node) {
    return sdk_number(node, table_data_pager_total) > changer_total;
}

static uint32_t changer_width(SdkNode node) {
    return changer(node) ? table_row_height() * changer_cells : 0;
}

static uint32_t slot_count(SdkNode node) {
    return table_less(page_count(node), pager_slots);
}

static uint32_t slot_page(SdkNode node, uint32_t slot) {
    uint32_t count = page_count(node);
    uint32_t current = current_page(node);
    if (count <= pager_slots || slot == 0) {
        return slot;
    }
    if (slot == pager_slots - 1) {
        return count - 1;
    }
    uint32_t centre = table_less(table_more(current, pager_near), count - 1 - pager_near);
    uint32_t page = centre + slot - pager_near;
    bool gap = (slot == 1 && page > 1) || (slot == pager_slots - table_halves && page + table_halves < count);
    return gap ? pager_gap : page;
}

static uint32_t cell_size(void) {
    return table_row_height();
}

SdkSize table_pager_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_size(cell_size() * (slot_count(node) + table_halves) + changer_width(node), table_row_height());
}

static void paint_page(SdkNode node, SdkPoint point, uint32_t page) {
    uint32_t cell = cell_size();
    uint32_t icon = sdk_token(sdk_token_icon_size);
    if (page == pager_gap) {
        sdk_icon(sdk_point(sdk_left(point) + table_centered(cell, icon), sdk_top(point) + table_centered(cell, icon)), sdk_size(icon, icon),
                 icon_gap, sdk_style_caption);
        return;
    }
    bool current = page == current_page(node);
    if (current) {
        sdk_rect(point, sdk_size(cell, cell), sdk_box_selection);
    }
    uint32_t style = current ? sdk_style_strong : sdk_style_body;
    SdkSize label = sdk_value_size((int32_t)(page + 1), 0, style);
    SdkPoint text = sdk_point(sdk_left(point) + table_centered(cell, sdk_width(label)), sdk_top(point) + table_centered(cell, sdk_height(label)));
    sdk_value_draw((int32_t)(page + 1), 0, text, style);
}

static void paint_turn(SdkPoint point, uint32_t icon_id, bool enabled) {
    uint32_t cell = cell_size();
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint corner = sdk_point(sdk_left(point) + table_centered(cell, icon), sdk_top(point) + table_centered(cell, icon));
    sdk_icon(corner, sdk_size(icon, icon), icon_id, enabled ? sdk_style_body : sdk_style_placeholder);
}

static void paint_changer(SdkNode node, SdkPoint point) {
    uint32_t cell = cell_size();
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t width = changer_width(node);
    SdkSize label = sdk_value_size((int32_t)page_size(node), 0, sdk_style_body);
    SdkPoint text = sdk_point(sdk_left(point) + padding, sdk_top(point) + table_centered(cell, sdk_height(label)));
    sdk_rect(sdk_point(sdk_left(point) + padding / table_halves, sdk_top(point)), sdk_size(width - padding, cell), sdk_box_field);
    sdk_value_draw((int32_t)page_size(node), 0, text, sdk_style_body);
    SdkPoint arrow = sdk_point(sdk_left(point) + width - padding / table_halves - icon, sdk_top(point) + table_centered(cell, icon));
    sdk_icon(arrow, sdk_size(icon, icon), icon_down, sdk_style_body);
}

static void speak_value(SdkNode node) {
    sdk_scratch_clear();
    table_speak_bytes(word_page, sizeof word_page - 1);
    table_speak_number(current_page(node) + 1);
    table_speak_bytes(word_of, sizeof word_of - 1);
    table_speak_number(page_count(node));
    if (changer(node)) {
        table_speak_bytes(word_per_page, sizeof word_per_page - 1);
        table_speak_number(page_size(node));
    }
}

static void expose(SdkNode node) {
    sdk_scratch_clear();
    table_speak_bytes(pager_name, sizeof pager_name - 1);
    sdk_a11y(node, sdk_role_group, sdk_ref_scratch);
    speak_value(node);
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

void table_pager_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t cell = cell_size();
    uint32_t slots = slot_count(node);
    sdk_rect(point, size, sdk_box_button_borderless | table_states(node) << sdk_variant_shift);
    paint_turn(point, icon_back, current_page(node) > 0);
    for (uint32_t slot = 0; slot < slots; slot++) {
        paint_page(node, sdk_point(sdk_left(point) + cell * (slot + 1), sdk_top(point)), slot_page(node, slot));
    }
    paint_turn(sdk_point(sdk_left(point) + cell * (slots + 1), sdk_top(point)), icon_forward, current_page(node) + 1 < page_count(node));
    if (changer(node)) {
        paint_changer(node, sdk_point(sdk_left(point) + cell * (slots + table_halves), sdk_top(point)));
    }
    sdk_focus(node, point, size);
    expose(node);
}

static uint32_t go_to(SdkNode node, uint32_t page) {
    uint32_t next = table_less(page, page_count(node) - 1);
    if (next != current_page(node)) {
        sdk_write_number(node, table_data_pager_page, (int32_t)next);
        sdk_action(node, table_data_pager_action);
    }
    return 1;
}

static uint32_t next_size(uint32_t size, bool larger) {
    uint32_t pick = larger ? sizes[0] : sizes[size_choices - 1];
    for (uint32_t i = 0; i < size_choices; i++) {
        uint32_t choice = sizes[larger ? size_choices - 1 - i : i];
        bool beyond = larger ? choice > size : choice < size;
        pick = beyond ? choice : pick;
    }
    return pick;
}

static uint32_t resized(SdkNode node, bool larger) {
    uint32_t next = next_size(page_size(node), larger);
    uint32_t first = current_page(node) * page_size(node);
    sdk_write_number(node, table_data_pager_page_size, (int32_t)next);
    sdk_write_number(node, table_data_pager_page, (int32_t)(first / next));
    sdk_action(node, table_data_pager_action);
    return 1;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    uint32_t page = current_page(node);
    switch (key) {
    case sdk_key_left: return go_to(node, page > 0 ? page - 1 : 0);
    case sdk_key_right: return go_to(node, page + 1);
    case sdk_key_home: return go_to(node, 0);
    case sdk_key_end: return go_to(node, page_count(node) - 1);
    case sdk_key_up: return changer(node) ? resized(node, false) : 0;
    case sdk_key_down: return changer(node) ? resized(node, true) : 0;
    default: return 0;
    }
}

static uint32_t pressed_at(SdkNode node, uint32_t left) {
    uint32_t cell = left / cell_size();
    uint32_t slots = slot_count(node);
    if (cell == 0) {
        return keyed(node, sdk_key_left);
    }
    if (cell == slots + 1) {
        return keyed(node, sdk_key_right);
    }
    if (cell > slots) {
        return changer(node) ? resized(node, true) : 1;
    }
    uint32_t page = slot_page(node, cell - 1);
    return page == pager_gap ? 1 : go_to(node, page);
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t cell = sdk_state(node);
    sdk_set_state(node, 0);
    return inside != 0 && cell > 0 ? pressed_at(node, (cell - 1) * cell_size()) : 1;
}

uint32_t table_pager_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_key) {
        return keyed(node, argument);
    }
    if (kind == sdk_event_press) {
        sdk_set_state(node, sdk_left(argument) / cell_size() + 1);
        return 1;
    }
    return kind == sdk_event_release ? released(node, argument) : 0;
}
