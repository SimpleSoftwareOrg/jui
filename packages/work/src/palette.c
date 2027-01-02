#include "palette.h"

#include "catalog.h"
#include "packages/shared/shared.h"
#include "rt/conv.h"

static uint32_t row_height(void) {
    return palette_more(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body));
}

static uint32_t empty_height(SdkNode node, uint32_t width, uint32_t body_max) {
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t inner = width > pad * palette_halves ? width - pad * palette_halves : 0;
    uint32_t text_h = sdk_height(sdk_text_size(node, work_palette_empty_text, sdk_style_caption, inner));
    return palette_less(text_h + pad * palette_halves, body_max);
}

static uint32_t body_of(SdkNode node, const PaletteLayout *layout, uint32_t max_h) {
    uint32_t head = layout->field_h + layout->div_h;
    uint32_t room = max_h > head ? max_h - head : 0;
    if (sdk_word(node, pal_word_valid_count) > 0) {
        return sdk_height(palette_span(node, layout, 0, room));
    }
    if (sdk_text_length(node, work_palette_query) > 0 && sdk_text_length(node, work_palette_empty_text) > 0) {
        return empty_height(node, sdk_width(layout->size), room);
    }
    return 0;
}

static PaletteLayout compute_layout(SdkNode node, SdkSize view) {
    uint32_t view_w = sdk_width(view);
    uint32_t view_h = sdk_height(view);
    bool narrow = view_w < palette_narrow_width;
    uint32_t width = narrow ? view_w : palette_less(view_w, palette_wide_width);
    uint32_t max_h = narrow ? view_h : view_h * palette_height_num / palette_height_den;
    uint32_t left = narrow ? 0 : (view_w - width) / palette_halves;
    uint32_t top = narrow ? 0 : view_h / palette_top_divisor;
    uint16_t row_h = conv_at_most_u16(row_height());
    uint16_t head_h = conv_at_most_u16(sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap));
    uint16_t div_h = conv_at_most_u16(sdk_token(sdk_token_divider_thickness));
    SdkSize size = sdk_size(width, 0);
    PaletteLayout layout = {sdk_point(left, top), size, row_h, div_h, row_h, head_h, 0, narrow};
    layout.body_h = conv_at_most_u16(body_of(node, &layout, max_h));
    layout.size = sdk_size(width, layout.field_h + (layout.body_h > 0 ? layout.div_h + layout.body_h : 0));
    return layout;
}

void work_palette_constrain(SdkNode node, SdkSize max) {
    if (!palette_open_now(node)) {
        if (sdk_state(node) != 0) {
            sdk_set_state(node, 0);
        }
        return;
    }
    if (max != 0) {
        sdk_overlay(node, sdk_overlay_modal);
        sdk_focus_scope(node, 1);
    }
}

SdkSize work_palette_measure(SdkNode node, SdkSize max) {
    return palette_open_now(node) ? max : 0;
}

static void save_query_hash(SdkNode node, PaletteHash query) {
    (void)sdk_set_word(node, pal_word_last_q_hash, query.hash);
    (void)sdk_set_word(node, pal_word_last_q_len, query.len);
}

static void open_init(SdkNode node) {
    if (palette_flag(node, pal_flag_open)) {
        return;
    }
    sdk_set_state(node, pal_flag_open | pal_flag_select | pal_flag_reveal);
    (void)sdk_set_word(node, pal_word_scroll, 0);
    save_query_hash(node, palette_slot_hash(node, work_palette_query));
    palette_sync(node, true);
}

static void send_query(SdkNode node) {
    if (sdk_acts(node, work_palette_query_action, 0) == 0) {
        palette_set_flag(node, pal_flag_pending, false);
        return;
    }
    uint32_t now = sdk_now_ms();
    bool early = palette_flag(node, pal_flag_query_time) && now - sdk_word(node, pal_word_query_at) < palette_throttle_ms;
    if (early || sdk_action(node, work_palette_query_action) == 0) {
        palette_set_flag(node, pal_flag_pending, true);
        return;
    }
    (void)sdk_set_word(node, pal_word_query_at, now);
    (void)sdk_set_word(node, pal_word_wait_at, now);
    palette_set_flag(node, pal_flag_query_time | pal_flag_waiting, true);
    palette_set_flag(node, pal_flag_pending, false);
}

static void tick_waiting(SdkNode node) {
    if (!palette_flag(node, pal_flag_waiting)) {
        return;
    }
    uint32_t waited = sdk_now_ms() - sdk_word(node, pal_word_wait_at);
    if (waited >= palette_wait_ms) {
        palette_set_flag(node, pal_flag_waiting, false);
        return;
    }
    uint32_t left = palette_wait_ms - waited;
    sdk_wake_after(node, sdk_token(sdk_token_motion_duration) > 0 ? palette_less(palette_step_ms, left) : left);
}

static void tick_pending(SdkNode node) {
    if (!palette_flag(node, pal_flag_pending)) {
        return;
    }
    send_query(node);
    if (palette_flag(node, pal_flag_pending)) {
        uint32_t elapsed = sdk_now_ms() - sdk_word(node, pal_word_query_at);
        sdk_wake_after(node, elapsed < palette_throttle_ms ? palette_throttle_ms - elapsed : palette_throttle_ms);
    }
    tick_waiting(node);
}

static uint32_t field_text_left(SdkPoint box) {
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    return sdk_left(box) + pad + icon + sdk_token(sdk_token_gap);
}

static void paint_selection(SdkNode node, SdkPoint origin) {
    uint32_t style = sdk_style_body | sdk_text_one_line;
    uint32_t caret_idx = sdk_text_edit(node, work_palette_query, sdk_edit_caret, 0);
    uint32_t anchor_idx = sdk_text_edit(node, work_palette_query, sdk_edit_anchor, 0);
    uint32_t caret_x = sdk_text_offset(node, work_palette_query, style, caret_idx);
    uint32_t anchor_x = sdk_text_offset(node, work_palette_query, style, anchor_idx);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    if (caret_x != anchor_x) {
        uint32_t low = palette_less(caret_x, anchor_x);
        sdk_rect(sdk_point(sdk_left(origin) + low, sdk_top(origin)), sdk_size(palette_more(caret_x, anchor_x) - low, line), sdk_box_selection);
    }
    if (sdk_writes(node, work_palette_query) != 0) {
        sdk_rect(sdk_point(sdk_left(origin) + caret_x, sdk_top(origin)), sdk_size(sdk_token(sdk_token_caret_width), line), sdk_box_caret);
    }
}

static void paint_field_box(SdkNode node, const PaletteLayout *layout) {
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint hover = sdk_hover_point(node);
    bool over = hover != sdk_hover_none && sdk_top(hover) < layout->field_h;
    uint32_t states = (sdk_focused(node) != 0 ? sdk_variant_focused : 0) | (over ? sdk_variant_hover : 0);
    sdk_rect(layout->box, sdk_size(sdk_width(layout->size), layout->field_h), sdk_box_field | states << sdk_variant_shift);
    SdkPoint icon_pt = sdk_point(sdk_left(layout->box) + pad, sdk_top(layout->box) + palette_centered(layout->field_h, icon));
    sdk_icon(icon_pt, sdk_size(icon, icon), palette_search_icon, sdk_style_caption);
}

static void edit_query(SdkNode node) {
    sdk_text_editor(node, work_palette_query, sdk_writes(node, work_palette_query) != 0 ? 0 : sdk_editor_read_only);
    if (palette_flag(node, pal_flag_select) && sdk_focused(node) != 0) {
        (void)sdk_text_edit(node, work_palette_query, sdk_edit_caret_to, 0);
        (void)sdk_text_edit(node, work_palette_query, sdk_edit_select_to, sdk_text_length(node, work_palette_query));
        palette_set_flag(node, pal_flag_select, false);
    }
}

static void paint_field(SdkNode node, const PaletteLayout *layout) {
    paint_field_box(node, layout);
    edit_query(node);
    uint32_t top = sdk_top(layout->box) + palette_centered(layout->field_h, sdk_token(sdk_token_line_height_body));
    SdkPoint origin = sdk_point(field_text_left(layout->box), top);
    sdk_text_draw(node, work_palette_query, origin, sdk_style_body | sdk_text_one_line);
    if (sdk_text_length(node, work_palette_query) == 0) {
        sdk_text_draw(node, work_palette_placeholder, origin, sdk_style_placeholder | sdk_text_one_line);
    }
    if (sdk_focused(node) != 0) {
        paint_selection(node, origin);
    }
}

static void fill_bar(uint32_t left, uint32_t top, uint32_t width, uint32_t height) {
    uint32_t first = sdk_path_point(sdk_point(left * sdk_path_unit, top * sdk_path_unit));
    uint32_t second = sdk_path_point(sdk_point((left + width) * sdk_path_unit, (top + height) * sdk_path_unit));
    if (first != sdk_path_none && second != sdk_path_none) {
        sdk_fill(first, palette_halves, sdk_token(sdk_token_color_primary));
    }
}

static uint32_t bar_way(SdkNode node, uint32_t travel) {
    uint32_t phase = (sdk_now_ms() - sdk_word(node, pal_word_wait_at)) % palette_bar_cycle_ms;
    uint32_t half = palette_bar_cycle_ms / palette_halves;
    return travel * (phase < half ? phase : palette_bar_cycle_ms - phase) / half;
}

static void paint_wait_bar(SdkNode node, const PaletteLayout *layout) {
    uint32_t top = sdk_top(layout->box) + layout->field_h;
    uint32_t left = sdk_left(layout->box);
    uint32_t width = sdk_width(layout->size);
    if (layout->body_h > 0) {
        sdk_rect(sdk_point(left, top), sdk_size(width, layout->div_h), sdk_box_divider);
    }
    if (!palette_flag(node, pal_flag_waiting)) {
        return;
    }
    bool moves = sdk_token(sdk_token_motion_duration) != 0;
    uint32_t part = moves ? width / palette_thirds : width;
    fill_bar(left + (moves ? bar_way(node, width - part) : 0), palette_more(top, palette_bar_height) - palette_bar_height, part, palette_bar_height);
}

static void paint_card(SdkNode node, const PaletteLayout *layout) {
    sdk_rect(layout->box, layout->size, sdk_box_card);
    sdk_overlay_box(node, layout->box, layout->size, sdk_box_card);
    sdk_clip(node, layout->box, layout->size);
    paint_field(node, layout);
    paint_wait_bar(node, layout);
}

static void prepare(SdkNode node) {
    open_init(node);
    palette_sync(node, false);
    tick_waiting(node);
}

void work_palette_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    if (!palette_open_now(node)) {
        return;
    }
    prepare(node);
    PaletteLayout layout = compute_layout(node, size);
    palette_reveal(node, &layout);
    paint_card(node, &layout);
    tick_pending(node);
    bool has_hover = false;
    PaletteItem hovered = {0};
    palette_update_hover(node, &layout, &has_hover, &hovered);
    PaletteDrawCtx ctx = {node, &layout, &hovered, has_hover};
    palette_paint_body(&ctx);
    sdk_focus(node, layout.box, layout.size);
    palette_expose_all(node, &layout);
}

static void close_palette(SdkNode node) {
    sdk_history_quiet(node);
    sdk_write_flag(node, work_palette_open, 0);
}

static uint32_t take_row(SdkNode node, uint32_t raw) {
    bool writes = sdk_writes(node, work_palette_chosen) != 0;
    uint32_t before = palette_copy(node, work_palette_chosen, 0, palette_kept_bytes);
    if (writes) {
        sdk_history_quiet(node);
        sdk_write_text(node, work_palette_chosen, shared_row_field(node, work_palette_rows, raw, "key"));
    }
    if (sdk_action(node, work_palette_action) != 0) {
        close_palette(node);
    } else if (writes) {
        palette_put(before);
        sdk_history_quiet(node);
        sdk_write_text(node, work_palette_chosen, sdk_ref_scratch);
    }
    return 1;
}

static uint32_t handle_nav(SdkNode node, uint32_t key) {
    PaletteLayout layout = compute_layout(node, sdk_child_size(node));
    int32_t page = (int32_t)palette_more(1, layout.row_h > 0 ? layout.body_h / layout.row_h : 1);
    switch (key) {
    case sdk_key_up: palette_move(node, -1); return 1;
    case sdk_key_down: palette_move(node, 1); return 1;
    case sdk_key_page_up: palette_move(node, -page); return 1;
    case sdk_key_page_down: palette_move(node, page); return 1;
    default: return 0;
    }
}

static uint32_t handle_key(SdkNode node, uint32_t key) {
    if (key == sdk_key_escape) {
        close_palette(node);
        return 1;
    }
    if (key == sdk_key_enter) {
        if (sdk_composing(node) != 0) {
            return 0;
        }
        PaletteItem item;
        return palette_chosen_item(node, &item) && palette_can_enter(node, item.raw) ? take_row(node, item.raw) : 1;
    }
    return handle_nav(node, key);
}

static uint32_t handle_change(SdkNode node) {
    PaletteHash query = palette_slot_hash(node, work_palette_query);
    if (query.hash == sdk_word(node, pal_word_last_q_hash) && query.len == sdk_word(node, pal_word_last_q_len)) {
        return 1;
    }
    save_query_hash(node, query);
    palette_set_flag(node, pal_flag_moved, false);
    send_query(node);
    return 1;
}

static uint32_t handle_press(SdkNode node, SdkPoint where) {
    PaletteLayout layout = compute_layout(node, sdk_child_size(node));
    if (sdk_top(where) < layout.field_h) {
        uint32_t left = field_text_left(0);
        uint32_t rel = sdk_left(where) > left ? sdk_left(where) - left : 0;
        uint32_t hit = sdk_text_hit(node, work_palette_query, sdk_style_body | sdk_text_one_line, sdk_point(rel, 0));
        (void)sdk_text_edit(node, work_palette_query, sdk_edit_caret_to, hit);
        return 1;
    }
    PaletteItem item;
    return palette_hit(node, &layout, where, &item) && !item.is_heading ? 1 : 0;
}

static uint32_t handle_part(SdkNode node, SdkPoint where) {
    PaletteLayout layout = compute_layout(node, sdk_child_size(node));
    if (sdk_top(where) < layout.field_h) {
        return palette_part_field;
    }
    PaletteItem item;
    if (palette_hit(node, &layout, where, &item) && !item.is_heading) {
        return palette_part_of(palette_field_hash(node, item.raw, "key"));
    }
    return 0;
}

static uint32_t handle_release(SdkNode node, uint32_t argument) {
    uint32_t part = sdk_pressed_part();
    if (argument == 0 || part <= palette_part_field) {
        return 0;
    }
    bool found = false;
    uint32_t raw = palette_row_by_part(node, part, &found);
    return found ? take_row(node, raw) : 0;
}

static uint32_t handle_rows(SdkNode node, uint32_t first) {
    PaletteLayout layout = compute_layout(node, sdk_child_size(node));
    uint32_t lines = sdk_word(node, pal_word_line_count);
    uint32_t shown = sdk_width(palette_span(node, &layout, sdk_word(node, pal_word_scroll), layout.body_h));
    uint32_t max_scroll = lines > shown ? lines - shown : 0;
    (void)sdk_set_word(node, pal_word_scroll, palette_less(first, max_scroll));
    return 1;
}

static uint32_t handle_text(SdkNode node, uint32_t code_point) {
    if (sdk_writes(node, work_palette_query) == 0) {
        return 0;
    }
    return sdk_text_edit(node, work_palette_query, sdk_edit_insert, code_point) != sdk_node_none ? 1 : 0;
}

static uint32_t close_and_say(SdkNode node) {
    close_palette(node);
    return 1;
}

static uint32_t pointer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return handle_part(node, argument);
    case sdk_event_parts: return palette_shown_word(node);
    case sdk_event_press: return handle_press(node, argument);
    case sdk_event_release: return handle_release(node, argument);
    case sdk_event_rows: return handle_rows(node, argument);
    default: return 0;
    }
}

uint32_t work_palette_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!palette_open_now(node)) {
        return 0;
    }
    palette_sync(node, false);
    switch (kind) {
    case sdk_event_dismiss: return close_and_say(node);
    case sdk_event_key: return handle_key(node, argument);
    case sdk_event_change: return handle_change(node);
    case sdk_event_text: return handle_text(node, argument);
    default: return pointer_event(node, kind, argument);
    }
}
