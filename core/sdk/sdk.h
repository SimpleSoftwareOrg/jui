#ifndef JUI_CORE_SDK_SDK_H
#define JUI_CORE_SDK_SDK_H

#include <stdint.h>

#include "core/sdk/sdk_abi.h"

enum {
    sdk_abi_version = 1
};

typedef uint32_t SdkNode;
typedef uint32_t SdkPoint;
typedef uint32_t SdkSize;
enum {
    sdk_pack_shift = 16,
    sdk_pack_mask = 65535,
    sdk_scroll_back = 65536,
    sdk_scroll_sideways = 131072,
    sdk_node_none = 65535,
    sdk_slot_first = 0,
    sdk_slot_weight = 7,
    sdk_slot_count = 16,
    sdk_style_body = 0,
    sdk_style_caption = 1,
    sdk_style_strong = 2,
    sdk_style_inverse = 3,
    sdk_style_placeholder = 4,
    sdk_style_link = 5,
    sdk_style_error = 6,
    sdk_style_count = 7,
    sdk_box_surface = 0,
    sdk_box_card = 1,
    sdk_box_divider = 2,
    sdk_box_button = 3,
    sdk_box_button_primary = 4,
    sdk_box_button_borderless = 5,
    sdk_box_field = 6,
    sdk_box_check_off = 7,
    sdk_box_check_on = 8,
    sdk_box_focus_ring = 9,
    sdk_box_caret = 10,
    sdk_box_selection = 11,
    sdk_box_placeholder = 12,
    sdk_box_count = 13,
    sdk_variant_shift = 8,
    sdk_variant_hover = 1,
    sdk_variant_pressed = 2,
    sdk_variant_focused = 4,
    sdk_variant_disabled = 8,
    sdk_text_masked = 256,
    sdk_text_one_line = 512,
    sdk_token_gap = 0,
    sdk_token_padding = 1,
    sdk_token_control_height = 2,
    sdk_token_control_padding = 3,
    sdk_token_radius = 4,
    sdk_token_border_width = 5,
    sdk_token_font_size_body = 6,
    sdk_token_font_size_caption = 7,
    sdk_token_line_height_body = 8,
    sdk_token_line_height_caption = 9,
    sdk_token_divider_thickness = 10,
    sdk_token_check_size = 11,
    sdk_token_icon_size = 12,
    sdk_token_card_padding = 13,
    sdk_token_focus_width = 14,
    sdk_token_caret_width = 15,
    sdk_token_color_text = 16,
    sdk_token_color_text_secondary = 17,
    sdk_token_color_text_inverse = 18,
    sdk_token_color_text_placeholder = 19,
    sdk_token_color_primary = 20,
    sdk_token_color_primary_hover = 21,
    sdk_token_color_primary_active = 22,
    sdk_token_color_border = 23,
    sdk_token_color_background = 24,
    sdk_token_color_container = 25,
    sdk_token_color_fill_hover = 26,
    sdk_token_color_divider = 27,
    sdk_token_color_focus = 28,
    sdk_token_color_selection = 29,
    sdk_token_color_error = 30,
    sdk_token_color_mask = 31,
    sdk_token_color_chart_1 = 32,
    sdk_token_color_chart_2 = 33,
    sdk_token_color_chart_3 = 34,
    sdk_token_color_chart_4 = 35,
    sdk_token_color_chart_5 = 36,
    sdk_token_color_chart_6 = 37,
    sdk_token_color_chart_7 = 38,
    sdk_token_color_chart_8 = 39,
    sdk_token_color_sequential_low = 40,
    sdk_token_color_sequential_high = 41,
    sdk_token_color_diverging_low = 42,
    sdk_token_color_diverging_middle = 43,
    sdk_token_color_diverging_high = 44,
    sdk_token_motion_duration = 45,
    sdk_token_motion_ease_x1 = 46,
    sdk_token_motion_ease_y1 = 47,
    sdk_token_motion_ease_x2 = 48,
    sdk_token_motion_ease_y2 = 49,
    sdk_token_scrollbar_size = 50,
    sdk_token_scrollbar_hover_size = 51,
    sdk_token_color_scrollbar_track = 52,
    sdk_token_color_link = 53,
    sdk_token_count = 54,
    sdk_role_none = 0,
    sdk_role_text = 1,
    sdk_role_button = 2,
    sdk_role_group = 3,
    sdk_role_image = 4,
    sdk_role_checkbox = 5,
    sdk_role_textbox = 6,
    sdk_role_list = 7,
    sdk_role_listitem = 8,
    sdk_role_separator = 9,
    sdk_role_status = 10,
    sdk_role_alert = 11,
    sdk_role_dialog = 12,
    sdk_role_tablist = 13,
    sdk_role_tab = 14,
    sdk_role_tabpanel = 15,
    sdk_role_menu = 16,
    sdk_role_menuitem = 17,
    sdk_role_navigation = 18,
    sdk_role_heading = 19,
    sdk_role_link = 20,
    sdk_role_radio = 21,
    sdk_role_switch = 22,
    sdk_role_slider = 23,
    sdk_role_progressbar = 24,
    sdk_role_tooltip = 25,
    sdk_role_date_time = 26,
    sdk_role_grid = 27,
    sdk_role_row = 28,
    sdk_role_cell = 29,
    sdk_role_columnheader = 30,
    sdk_role_combobox = 31,
    sdk_role_listbox = 32,
    sdk_role_option = 33,
    sdk_role_tree = 34,
    sdk_role_treeitem = 35,
    sdk_a11y_disabled = 1,
    sdk_a11y_checked = 2,
    sdk_a11y_mixed = 4,
    sdk_a11y_expanded = 8,
    sdk_a11y_has_expanded = 16,
    sdk_a11y_selected = 32,
    sdk_a11y_has_selected = 64,
    sdk_a11y_focused = 128,
    sdk_a11y_focusable = 256,
    sdk_a11y_read_only = 512,
    sdk_a11y_required = 1024,
    sdk_a11y_invalid = 2048,
    sdk_a11y_busy = 4096,
    sdk_a11y_hidden = 8192,
    sdk_a11y_removed = 16384,
    sdk_a11y_has_checked = 32768,
    sdk_a11y_live_polite = 65536,
    sdk_a11y_live_assertive = 131072,
    sdk_a11y_current = 262144,
    sdk_a11y_multiline = 524288,
    sdk_a11y_active = 1048576,
    sdk_a11y_positioned = 2097152,
    sdk_option_label = 0,
    sdk_option_value = 1,
    sdk_option_message = 2,
    sdk_option_condition = 3,
    sdk_option_title = 4,
    sdk_option_slot_mask = 255,
    sdk_option_field_shift = 8,
    sdk_option_field_mask = 15,
    sdk_option_index_shift = 12,
    sdk_ref_model = 253,
    sdk_ref_argument = 254,
    sdk_ref_row = 251,
    sdk_ref_scratch = 252,
    sdk_ref_local = 250,
    sdk_byte_end = 256,
    sdk_overlay_modal = 1,
    sdk_overlay_anchored = 2,
    sdk_overlay_toast = 3,
    sdk_event_press = 0,
    sdk_event_release = 1,
    sdk_event_key = 2,
    sdk_event_text = 3,
    sdk_event_focus = 4,
    sdk_event_blur = 5,
    sdk_event_scroll = 6,
    sdk_event_context = 7,
    sdk_event_dismiss = 8,
    sdk_event_change = 9,
    sdk_event_route = 11,
    sdk_event_count = 12,
    sdk_key_enter = 1,
    sdk_key_space = 2,
    sdk_key_backspace = 3,
    sdk_key_delete = 4,
    sdk_key_left = 5,
    sdk_key_right = 6,
    sdk_key_home = 7,
    sdk_key_end = 8,
    sdk_key_select_left = 9,
    sdk_key_select_right = 10,
    sdk_key_select_all = 11,
    sdk_key_tab = 12,
    sdk_key_back_tab = 13,
    sdk_key_page_up = 14,
    sdk_key_page_down = 15,
    sdk_key_up = 16,
    sdk_key_down = 17,
    sdk_key_escape = 18,
    sdk_edit_insert = 0,
    sdk_edit_erase_back = 1,
    sdk_edit_erase_forward = 2,
    sdk_edit_caret_to = 3,
    sdk_edit_select_to = 4,
    sdk_edit_caret = 5,
    sdk_edit_anchor = 6,
    sdk_axis_horizontal = 0,
    sdk_axis_vertical = 1,
    sdk_stack_axis_shift = 0,
    sdk_stack_justify_shift = 1,
    sdk_stack_align_shift = 4,
    sdk_stack_gap_shift = 7,
    sdk_stack_field_mask = 7,
    sdk_justify_start = 0,
    sdk_justify_center = 1,
    sdk_justify_end = 2,
    sdk_justify_space_between = 3,
    sdk_justify_space_around = 4,
    sdk_justify_space_evenly = 5,
    sdk_justify_stretch = 6,
    sdk_align_start = 0,
    sdk_align_center = 1,
    sdk_align_end = 2,
    sdk_align_stretch = 3,
};

typedef void (*SdkConstrain)(SdkNode node, SdkSize max);
typedef SdkSize (*SdkMeasure)(SdkNode node, SdkSize max);
typedef void (*SdkPaint)(SdkNode node, SdkPoint point, SdkSize size);
typedef uint32_t (*SdkEvent)(SdkNode node, uint32_t kind, uint32_t argument);
typedef uint32_t (*SdkCall)(SdkNode node);
typedef struct {
    SdkConstrain constrain;
    SdkMeasure measure;
    SdkPaint paint;
    SdkEvent event;
} SdkComponent;

typedef struct {
    uint32_t name;
    SdkCall call;
} SdkFunction;

typedef struct {
    uint32_t abi_hash;
    uint32_t catalog_hash;
    uint32_t component_count;
    const SdkComponent *components;
    uint32_t function_count;
    const SdkFunction *functions;
    uint32_t text_count;
    const char *const *texts;
} SdkPackage;

uint32_t sdk_child_count(SdkNode node);
SdkNode sdk_child(SdkNode node, uint32_t index);
uint32_t sdk_kind(SdkNode node);
int32_t sdk_number(SdkNode node, uint32_t slot);
uint32_t sdk_data_count(SdkNode node);
int32_t sdk_data_value(SdkNode node, uint32_t index);
uint32_t sdk_state(SdkNode node);
void sdk_set_state(SdkNode node, uint32_t value);
uint32_t sdk_anchor(SdkNode node);
void sdk_set_anchor(SdkNode node, uint32_t value);
void sdk_write_number(SdkNode node, uint32_t slot, int32_t value);
void sdk_write_flag(SdkNode node, uint32_t slot, uint32_t value);
void sdk_constrain(SdkNode child, SdkSize max);
SdkSize sdk_child_size(SdkNode child);
void sdk_place(SdkNode child, SdkPoint point, SdkSize size);
SdkSize sdk_stack_measure(SdkNode node, SdkSize max, uint32_t layout);
void sdk_stack_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t layout);
SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style, uint32_t max_width);
void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style);
void sdk_ink(SdkNode node, uint32_t style);
uint32_t sdk_text_length(SdkNode node, uint32_t slot);
uint32_t sdk_text_offset(SdkNode node, uint32_t slot, uint32_t style, uint32_t index);
uint32_t sdk_text_index(SdkNode node, uint32_t slot, uint32_t style, uint32_t offset);
SdkPoint sdk_text_point(SdkNode node, uint32_t slot, uint32_t style, uint32_t index);
uint32_t sdk_text_hit(SdkNode node, uint32_t slot, uint32_t style, SdkPoint point);
uint32_t sdk_text_edit(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument);
void sdk_rect(SdkPoint point, SdkSize size, uint32_t box);
void sdk_icon(SdkPoint point, SdkSize size, uint32_t icon, uint32_t style);
void sdk_clip(SdkNode node, SdkPoint point, SdkSize size);
uint32_t sdk_token(uint32_t token);
void sdk_focus(SdkNode node, SdkPoint point, SdkSize size);
uint32_t sdk_focused(SdkNode node);
uint32_t sdk_composing(SdkNode node);
void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot);
void sdk_a11y_state(SdkNode node, uint32_t flags, uint32_t value_slot);
void sdk_action(SdkNode node, uint32_t slot);
void sdk_scroll(SdkNode node, SdkPoint point, SdkSize size, uint32_t axis);
void sdk_hide(SdkNode child);
uint32_t sdk_text_hash(SdkNode node, uint32_t slot);
uint32_t sdk_option(uint32_t slot, uint32_t index, uint32_t field);
uint32_t sdk_option_count(SdkNode node, uint32_t slot);
uint32_t sdk_list_contains(SdkNode node, uint32_t slot, uint32_t option);
void sdk_list_toggle(SdkNode node, uint32_t slot, uint32_t option, uint32_t exclusive);
int32_t sdk_number_scaled(SdkNode node, uint32_t slot, uint32_t scale);
void sdk_write_scaled(SdkNode node, uint32_t slot, int32_t value, uint32_t scale);
uint32_t sdk_focus_visible(SdkNode node);
uint32_t sdk_hovered(SdkNode node);
uint32_t sdk_pressed(SdkNode node);
uint32_t sdk_check_failed(SdkNode node, uint32_t slot);
uint32_t sdk_argument(uint32_t text);
uint32_t sdk_model(uint32_t text);
void sdk_write_text(SdkNode node, uint32_t target, uint32_t source);
void sdk_list_push(SdkNode node, uint32_t target, uint32_t source);
uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into);
void sdk_image(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);
void sdk_overlay(SdkNode node, uint32_t layer);
void sdk_focus_scope(SdkNode node, uint32_t trap);
SdkNode sdk_parent(SdkNode node);
SdkNode sdk_node_named(SdkNode node, uint32_t slot);
uint32_t sdk_now_ms(void);
void sdk_wake_after(SdkNode node, uint32_t delay);
void sdk_a11y_description(SdkNode node, uint32_t slot);
uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role);
void sdk_a11y_row_box(uint32_t entry, SdkPoint point, SdkSize size);
void sdk_a11y_row_text(uint32_t entry, uint32_t slot);
void sdk_a11y_row_position(uint32_t entry, uint32_t axis, uint32_t index, uint32_t count);
void sdk_a11y_row_state(uint32_t entry, uint32_t flags);
void sdk_a11y_row_level(uint32_t entry, uint32_t level);
enum {
    sdk_path_unit = 4,
    sdk_path_none = 65535,
    sdk_pen_width_mask = 255,
    sdk_pen_cap_shift = 8,
    sdk_pen_join_shift = 10,
    sdk_pen_style_mask = 3,
    sdk_pen_closed = 4096,
    sdk_pen_dash_shift = 16,
    sdk_pen_gap_shift = 24,
    sdk_pen_length_mask = 255,
    sdk_cap_butt = 0,
    sdk_cap_round = 1,
    sdk_cap_square = 2,
    sdk_join_miter = 0,
    sdk_join_round = 1,
    sdk_join_bevel = 2,
    sdk_area_fade_shift = 16,
    sdk_turn_whole = 4096,
};

uint32_t sdk_path_point(SdkPoint point);
void sdk_stroke(uint32_t first, uint32_t count, uint32_t colour, uint32_t pen);
void sdk_fill(uint32_t first, uint32_t count, uint32_t colour);
void sdk_area(uint32_t first, uint32_t count, uint32_t baseline, uint32_t colour);
void sdk_arc(SdkPoint centre, uint32_t radii, uint32_t turns, uint32_t colour);
void sdk_layer(SdkNode node);
uint32_t sdk_list_count(SdkNode node, uint32_t slot);
int32_t sdk_list_value(SdkNode node, uint32_t slot, uint32_t index);
enum {
    sdk_format_decimals_mask = 15,
    sdk_format_compact = 16,
    sdk_format_percent = 32,
};

SdkSize sdk_value_size(int32_t value, uint32_t format, uint32_t style);
void sdk_value_draw(int32_t value, uint32_t format, SdkPoint point, uint32_t style);
SdkSize sdk_item_size(SdkNode node, uint32_t item, uint32_t style);
void sdk_item_draw(SdkNode node, uint32_t item, SdkPoint point, uint32_t style);
enum {
    sdk_key_word_left = 19,
    sdk_key_word_right = 20,
    sdk_key_select_word_left = 21,
    sdk_key_select_word_right = 22,
    sdk_key_select_home = 23,
    sdk_key_select_end = 24,
    sdk_key_text_start = 25,
    sdk_key_text_end = 26,
    sdk_key_select_text_start = 27,
    sdk_key_select_text_end = 28,
    sdk_key_erase_word_back = 29,
    sdk_key_erase_word_forward = 30,
    sdk_key_copy = 31,
    sdk_key_cut = 32,
    sdk_key_paste = 33,
    sdk_key_undo = 34,
    sdk_key_redo = 35,
    sdk_editor_masked = 1,
    sdk_editor_read_only = 2,
    sdk_editor_disabled = 4,
    sdk_editor_number = 8,
    sdk_editor_limit_shift = 16,
};

void sdk_text_editor(SdkNode node, uint32_t slot, uint32_t flags);
enum {
    sdk_history_can_undo = 1,
    sdk_history_can_redo = 2,
};

uint32_t sdk_undo(SdkNode node);
uint32_t sdk_redo(SdkNode node);
uint32_t sdk_history(SdkNode node);
enum {
    sdk_selection_multiple = 1,
    sdk_select_only = 1,
    sdk_select_toggle = 2,
    sdk_select_range = 3,
    sdk_select_all = 4,
    sdk_select_none = 5,
};

void sdk_selection(SdkNode node, uint32_t slot, uint32_t flags);
uint32_t sdk_selected(SdkNode node, uint32_t item);
uint32_t sdk_select(SdkNode node, uint32_t item, uint32_t how);
void sdk_shortcut(SdkNode node, uint32_t slot);
void sdk_focus_move(SdkNode node);
void sdk_write_to(SdkNode node, SdkNode owner, uint32_t target, uint32_t source);
void sdk_overlay_children(SdkNode node, uint32_t first, uint32_t layer);
void sdk_overlay_box(SdkNode node, SdkPoint point, SdkSize size, uint32_t box);
uint32_t sdk_text_byte(SdkNode node, uint32_t slot, uint32_t index);
void sdk_scratch_clear(void);
uint32_t sdk_scratch_put(uint32_t byte);
void sdk_row_key(SdkNode key_node, uint32_t key_slot);
uint32_t sdk_row_field(SdkNode node, uint32_t slot, uint32_t row);
uint32_t sdk_list_has(SdkNode item, SdkNode owner, uint32_t target, uint32_t source);
void sdk_list_flip(SdkNode item, SdkNode owner, uint32_t target, uint32_t source);
void sdk_list_pick(SdkNode item, SdkNode owner, uint32_t target, uint32_t source);
void sdk_visible_range(SdkNode node, uint32_t slot, uint32_t first, uint32_t count);
enum {
    sdk_modifier_shift = 1,
    sdk_modifier_control = 2,
    sdk_modifier_alt = 4,
    sdk_modifier_meta = 8,
    sdk_modifier_primary = 16,
    sdk_mime_csv = 0,
    sdk_mime_text = 1,
    sdk_mime_json = 2,
    sdk_mime_binary = 3,
    sdk_route_push = 0,
    sdk_route_replace = 1,
    sdk_route_back = 2,
};

uint32_t sdk_modifiers(void);
void sdk_escape_target(SdkNode node);
void sdk_key_editor(SdkNode node, uint32_t flags);
enum {
    sdk_variant_error = 16,
};

void sdk_disable(SdkNode node);
uint32_t sdk_disabled(SdkNode node);
void sdk_a11y_name_from(SdkNode node, SdkNode source, uint32_t slot);
uint32_t sdk_save_begin(SdkNode node, uint32_t slot, uint32_t mime);
uint32_t sdk_save_write(SdkNode node, uint32_t slot);
void sdk_save_end(void);
void sdk_route_changed(SdkNode node, uint32_t slot, uint32_t how);
uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role, SdkPoint point, SdkSize size);
uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role);
void sdk_a11y_row_box(uint32_t entry, SdkPoint point, SdkSize size);
void sdk_a11y_row_text(uint32_t entry, uint32_t slot);
void sdk_a11y_row_position(uint32_t entry, uint32_t axis, uint32_t index, uint32_t count);
void sdk_a11y_row_state(uint32_t entry, uint32_t flags);
void sdk_a11y_row_level(uint32_t entry, uint32_t level);

static inline SdkSize sdk_size(uint32_t width, uint32_t height) {
    return width << sdk_pack_shift | (height & sdk_pack_mask);
}

static inline uint32_t sdk_width(SdkSize size) {
    return size >> sdk_pack_shift;
}

static inline uint32_t sdk_height(SdkSize size) {
    return size & sdk_pack_mask;
}

static inline SdkPoint sdk_point(uint32_t left, uint32_t top) {
    return left << sdk_pack_shift | (top & sdk_pack_mask);
}

static inline uint32_t sdk_left(SdkPoint point) {
    return point >> sdk_pack_shift;
}

static inline uint32_t sdk_top(SdkPoint point) {
    return point & sdk_pack_mask;
}

#endif
