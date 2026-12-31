#include "parts.h"

enum {
    overlay_button_action = 1
};

typedef struct {
    SdkPoint point;
    SdkSize size;
} Area;

static bool hidden_child(SdkNode child) {
    return sdk_child_size(child) == 0 || sdk_kind(child) <= overlay_sheet || sdk_kind(child) == sdk_node_none;
}

static uint32_t first_action(SdkNode node) {
    uint32_t index = sdk_child_count(node);
    while (index > 0) {
        SdkNode child = sdk_child(node, index - 1);
        if (!hidden_child(child) && sdk_acts(child, overlay_button_action, 0) == 0) {
            break;
        }
        index--;
    }
    return index == 0 && sdk_kind(node) == overlay_sheet ? sdk_child_count(node) : index;
}

static uint32_t body_height(SdkNode node, uint32_t first) {
    uint32_t height = 0;
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 0; i < first; i++) {
        SdkNode child = sdk_child(node, i);
        if (hidden_child(child)) {
            continue;
        }
        height += sdk_height(sdk_child_size(child)) + gap;
    }
    return height > gap ? height - gap : 0;
}

static SdkSize run_size(SdkNode node, uint32_t first, bool stacked) {
    uint32_t width = 0, height = 0;
    uint32_t count = 0, gap = sdk_token(sdk_token_gap);
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (hidden_child(child)) {
            continue;
        }
        SdkSize button = sdk_child_size(child);
        if (stacked) {
            height += sdk_height(button) + (count > 0 ? gap : 0);
            width = overlay_more(width, sdk_width(button));
        } else {
            width += sdk_width(button) + (count > 0 ? gap : 0);
            height = overlay_more(height, sdk_height(button));
        }
        count++;
    }
    return sdk_size(width, height);
}

static SdkSize actions_size(SdkNode node, uint32_t width, uint32_t first) {
    bool stacked = sdk_width(run_size(node, first, false)) > width;
    return run_size(node, first, stacked);
}

static uint32_t inset(uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    return width > padding ? width - padding : 0;
}

static uint32_t dialog_width(SdkSize max) {
    return inset(overlay_bounded(max, overlay_dialog_width + sdk_token(sdk_token_card_padding) * overlay_halves));
}

static uint32_t footer_height(SdkNode node, uint32_t width, uint32_t first) {
    uint32_t actions = sdk_height(actions_size(node, width, first));
    return actions > 0 ? sdk_token(sdk_token_gap) * overlay_halves + actions : 0;
}

static void constrain_children(SdkNode node, SdkSize max) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (sdk_kind(child) == sdk_node_none) {
            sdk_hide(child);
        }
        sdk_constrain(child, max);
    }
}

static bool lifted(SdkNode node, uint32_t slot, SdkSize max) {
    if (!overlay_live(node, slot, max)) {
        overlay_hide_from(node, 0);
        return false;
    }
    sdk_overlay(node, sdk_overlay_modal);
    sdk_focus_scope(node, 1);
    return true;
}

void overlay_dialog_constrain(SdkNode node, SdkSize max) {
    if (lifted(node, overlay_dialog_open, max)) {
        constrain_children(node, sdk_size(inset(dialog_width(max)), sdk_height(max)));
    }
}

SdkSize overlay_dialog_measure(SdkNode node, SdkSize max) {
    if (!overlay_live(node, overlay_dialog_open, max)) {
        return 0;
    }
    uint32_t width = dialog_width(max);
    uint32_t content = inset(width);
    uint32_t first = first_action(node);
    uint32_t around = sdk_token(sdk_token_card_padding) * overlay_halves + overlay_heading(node, overlay_dialog_title, content);
    return sdk_size(width, overlay_less(around + body_height(node, first) + footer_height(node, content, first), sdk_height(max)));
}

static void place_actions(SdkNode node, Area inner, uint32_t body, uint32_t first) {
    uint32_t width = sdk_width(inner.size), gap = sdk_token(sdk_token_gap);
    bool stacked = sdk_width(run_size(node, first, false)) > width;
    SdkSize run = run_size(node, first, stacked);
    uint32_t run_width = sdk_width(run), right = sdk_left(inner.point) + width;
    uint32_t top = sdk_top(inner.point) + body + gap * overlay_halves;
    uint32_t left = right > run_width ? right - run_width : 0;
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (hidden_child(child)) {
            continue;
        }
        SdkSize button = sdk_child_size(child);
        uint32_t button_width = sdk_width(button);
        left = stacked ? (right > button_width ? right - button_width : 0) : left;
        sdk_place(child, sdk_point(left, top), button);
        left += button_width + gap;
        top += stacked ? sdk_height(button) + gap : 0;
    }
}

static uint32_t first_height(SdkNode node, uint32_t first) {
    return first > 0 && !hidden_child(sdk_child(node, 0)) ? sdk_height(sdk_child_size(sdk_child(node, 0))) : 0;
}

static void place_body(SdkNode node, Area inner, uint32_t first, uint32_t given) {
    uint32_t top = sdk_top(inner.point);
    for (uint32_t i = 0; i < first; i++) {
        SdkNode child = sdk_child(node, i);
        if (hidden_child(child)) {
            continue;
        }
        uint32_t height = sdk_height(sdk_child_size(child)) - (i == 0 ? given : 0);
        sdk_place(child, sdk_point(sdk_left(inner.point), top), sdk_size(sdk_width(inner.size), height));
        top += height + sdk_token(sdk_token_gap);
    }
}

static Area panel(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t inner = inset(sdk_width(size));
    uint32_t heading = overlay_heading(node, slot, inner);
    uint32_t height = inset(sdk_height(size));
    sdk_rect(point, size, sdk_box_card);
    sdk_overlay_box(node, point, size, sdk_box_card);
    SdkPoint title = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_text_draw_width(node, slot, title, sdk_style_strong | inner << sdk_text_width_shift);
    return (Area){title + sdk_point(0, heading), sdk_size(inner, height - overlay_less(heading, height))};
}

static void scroll_panel(SdkNode node, Area inner) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    sdk_scroll(node, inner.point - sdk_point(padding, 0), inner.size + sdk_size(padding * overlay_halves, 0), sdk_axis_vertical);
}

static void layout_panel(SdkNode node, Area inner) {
    uint32_t first = first_action(node);
    uint32_t body = body_height(node, first);
    uint32_t wanted = body + footer_height(node, sdk_width(inner.size), first);
    uint32_t room = sdk_height(inner.size);
    uint32_t height = first_height(node, first);
    uint32_t given = wanted > room ? wanted - room : 0;
    bool low = given > height - overlay_less(height, sdk_token(sdk_token_control_height));
    if (low && first > 1) {
        sdk_stack_place(node, inner.point, inner.size, overlay_column());
    } else {
        given = low ? height - overlay_less(height, room) : given;
        place_body(node, inner, first, given);
        place_actions(node, inner, body - given, first);
    }
    scroll_panel(node, inner);
}

static void paint_panel(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    Area inner = panel(node, slot, point, size);
    layout_panel(node, inner);
}

static const uint32_t child_dialog_bit = 2147483648u;

static bool child_dialog_open(SdkNode node) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (sdk_kind(child) == overlay_dialog && sdk_child_size(child) != 0) {
            return true;
        }
    }
    return false;
}

static uint32_t dialog_top(SdkNode node, SdkSize size, SdkSize card) {
    uint32_t room = sdk_height(size) > sdk_height(card) ? sdk_height(size) - sdk_height(card) : 0;
    uint32_t mark = sdk_mark(node);
    uint32_t child = child_dialog_open(node) ? child_dialog_bit : 0;
    bool kept = (mark & ~child_dialog_bit) == size && (child == 0 || (mark & child_dialog_bit) != 0);
    uint32_t top = kept ? overlay_less(sdk_state(node), room) : overlay_centered(sdk_height(size), sdk_height(card));
    if (mark != (size | child)) {
        sdk_set_mark(node, size | child);
    }
    overlay_settle(node, top);
    return top;
}

void overlay_dialog_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize card = overlay_dialog_measure(node, size);
    if (card == 0) {
        overlay_hide_from(node, 0);
        if (sdk_mark(node) != 0) {
            sdk_set_mark(node, 0);
        }
        return;
    }
    uint32_t left = sdk_left(point) + overlay_centered(sdk_width(size), sdk_width(card));
    paint_panel(node, overlay_dialog_title, sdk_point(left, sdk_top(point) + dialog_top(node, size, card)), card);
    sdk_a11y(node, sdk_role_dialog, overlay_dialog_title);
}

uint32_t overlay_dialog_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_closing(kind, argument)) {
        return 0;
    }
    if (!overlay_shown(node, overlay_dialog_persistent)) {
        sdk_history_quiet(node);
        sdk_write_flag(node, overlay_dialog_open, 0);
    }
    return 1;
}

static bool sheet_beside(SdkNode node) {
    return sdk_number(node, overlay_sheet_side) == overlay_sheet_side_end;
}

static uint32_t spared(uint32_t length) {
    uint32_t left = length > overlay_touch_target ? length - overlay_touch_target : 0;
    return length < sdk_pack_mask ? left : length;
}

static SdkSize sheet_room(SdkNode node, SdkSize max) {
    if (sheet_beside(node)) {
        return sdk_size(overlay_less(spared(sdk_width(max)), overlay_sheet_width), sdk_height(max));
    }
    return sdk_size(sdk_width(max), spared(sdk_height(max)));
}

static SdkSize sheet_inner(SdkNode node, SdkSize max) {
    SdkSize room = sheet_room(node, max);
    uint32_t width = inset(sdk_width(room));
    uint32_t height = sdk_height(room);
    uint32_t inner = inset(height);
    uint32_t heading = overlay_heading(node, overlay_sheet_title, width);
    return sdk_size(width, height < sdk_pack_mask ? inner - overlay_less(heading, inner) : height);
}

void overlay_sheet_constrain(SdkNode node, SdkSize max) {
    if (lifted(node, overlay_sheet_open, max)) {
        SdkSize inner = sheet_inner(node, max);
        constrain_children(node, sdk_size(sdk_width(inner), sdk_height(max)));
    }
}

SdkSize overlay_sheet_measure(SdkNode node, SdkSize max) {
    if (!overlay_live(node, overlay_sheet_open, max)) {
        return 0;
    }
    uint32_t width = sdk_width(sheet_room(node, max));
    SdkSize inner = sheet_inner(node, max);
    uint32_t first = first_action(node);
    uint32_t body = body_height(node, first);
    uint32_t inner_width = sdk_width(inner);
    uint32_t footer = footer_height(node, inner_width, first);
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    uint32_t heading = overlay_heading(node, overlay_sheet_title, inner_width);
    uint32_t content = overlay_less(body + footer, sdk_height(inner));
    bool tall = sheet_beside(node) && sdk_height(max) < sdk_pack_mask;
    return sdk_size(width, tall ? sdk_height(max) : padding + heading + content);
}

static void sheet_panel(SdkNode node, SdkPoint point, SdkSize size) {
    Area inner = panel(node, overlay_sheet_title, point, size);
    layout_panel(node, inner);
}

void overlay_sheet_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize panel = overlay_sheet_measure(node, size);
    if (panel == 0) {
        overlay_hide_from(node, 0);
        return;
    }
    SdkSize room = sheet_room(node, size);
    bool beside = sheet_beside(node);
    uint32_t width = overlay_less(sdk_width(panel), sdk_width(room));
    uint32_t height = overlay_less(sdk_height(panel), sdk_height(room));
    panel = sdk_size(width, height);
    uint32_t left = sdk_left(point) + (beside ? sdk_width(size) - width : 0);
    uint32_t top = sdk_top(point) + (beside ? 0 : sdk_height(size) - height);
    sheet_panel(node, sdk_point(left, top), panel);
    sdk_a11y(node, sdk_role_dialog, overlay_sheet_title);
}

uint32_t overlay_sheet_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_closing(kind, argument)) {
        return 0;
    }
    sdk_history_quiet(node);
    sdk_write_flag(node, overlay_sheet_open, 0);
    return 1;
}
