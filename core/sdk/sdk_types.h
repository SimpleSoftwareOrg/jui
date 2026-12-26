#ifndef JUI_CORE_SDK_SDK_TYPES_H
#define JUI_CORE_SDK_SDK_TYPES_H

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
    sdk_scroll_pan = 262144,
    sdk_node_none = 65535,
    sdk_hover_none = 65535,
    sdk_hover_text = 2,
    sdk_slot_first = 0,
    sdk_slot_weight = 7,
    sdk_slot_count = 16,
    sdk_value_slot = 1,
    sdk_value_slots = 255,
    sdk_value_lifted = 256,
    sdk_value_number = 2048,
    sdk_value_wide = 4096,
    sdk_value_passes = 8192,
    sdk_value_scrolls = 16384,
    sdk_value_scrolls_all = 32768,
    sdk_value_scrolls_rest = 65536,
    sdk_value_open = 131072,
    sdk_value_form = 262144,
    sdk_value_pair = 524288,
    sdk_style_body = 0,
    sdk_style_caption = 1,
    sdk_style_strong = 2,
    sdk_style_inverse = 3,
    sdk_style_placeholder = 4,
    sdk_style_link = 5,
    sdk_style_error = 6,
    sdk_style_borderless = 7,
    sdk_style_code = 8,
    sdk_style_added = 9,
    sdk_style_removed = 10,
    sdk_style_heading = 11,
    sdk_style_note = 12,
    sdk_style_title = 13,
    sdk_style_heading_error = 14,
    sdk_style_chosen = 15,
    sdk_style_chosen_caption = 16,
    sdk_style_badge = 17,
    sdk_style_quiet = 18,
    sdk_style_page = 19,
    sdk_style_count = 20,
    sdk_box_surface = 0,
    sdk_box_card = 1,
    sdk_box_divider = 2,
    sdk_box_button = 3,
    sdk_box_button_primary = 4,
    sdk_box_button_borderless = 5,
    sdk_box_field = 6,
    sdk_box_check_off = 7,
    sdk_box_check_on = 8,
    sdk_box_check_mark = 13,
    sdk_box_check_mixed = 14,
    sdk_box_focus_ring = 9,
    sdk_box_caret = 10,
    sdk_box_selection = 11,
    sdk_box_placeholder = 12,
    sdk_box_popup = 15,
    sdk_box_ink = 16,
    sdk_box_mark = 17,
    sdk_box_mark_sign = 18,
    sdk_box_item = 19,
    sdk_box_page = 20,
    sdk_box_radio_off = 21,
    sdk_box_radio_on = 22,
    sdk_box_count = 23,
    sdk_variant_shift = 8,
    sdk_variant_hover = 1,
    sdk_variant_pressed = 2,
    sdk_variant_focused = 4,
    sdk_variant_disabled = 8,
    sdk_text_masked = 256,
    sdk_text_one_line = 512,
    sdk_text_width_shift = 16,
    sdk_text_uncut = 1024,
    sdk_text_slid = 2048,
    sdk_text_tone_shift = 12,
    sdk_text_tones = 28672,
    sdk_text_strong = 32768,
    sdk_tone_plain = 0,
    sdk_tone_quiet = 1,
    sdk_tone_accent = 2,
    sdk_tone_success = 3,
    sdk_tone_warning = 4,
    sdk_tone_error = 5,
    sdk_tone_on_error = 6,
    sdk_tone_count = 7,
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
    sdk_token_color_text_button = 54,
    sdk_token_color_popup = 55,
    sdk_token_color_success_text = 56,
    sdk_token_color_error_text = 57,
    sdk_token_font_size_heading = 58,
    sdk_token_line_height_heading = 59,
    sdk_token_font_size_title = 60,
    sdk_token_line_height_title = 61,
    sdk_token_color_mark = 62,
    sdk_token_color_mark_sign = 63,
    sdk_token_color_mark_text = 64,
    sdk_token_mark_radius = 65,
    sdk_token_color_page_active = 66,
    sdk_token_color_page_active_border = 67,
    sdk_token_color_warning_text = 68,
    sdk_token_color_error_hover = 69,
    sdk_token_color_error_active = 70,
    sdk_token_color_text_on_error = 71,
    sdk_token_check_radius = 72,
    sdk_token_radio_size = 73,
    sdk_token_count = 74,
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
    sdk_fit_fill = 0,
    sdk_fit_contain = 1,
    sdk_fit_cover = 2,
    sdk_fit_none = 4,
    sdk_fit_scale_down = 5,
    sdk_fit_shift = 16,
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
    sdk_role_radiogroup = 36,
    sdk_role_log = 37,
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
    sdk_a11y_protected = 4194304,
    sdk_a11y_drawn_order = 8388608,
    sdk_a11y_shortened = 16777216,
    sdk_a11y_reads_on = 33554432,
    sdk_a11y_reads_back = 67108864,
    sdk_a11y_row_cap = 192,
    sdk_option_label = 0,
    sdk_option_value = 1,
    sdk_option_message = 2,
    sdk_option_condition = 3,
    sdk_option_title = 4,
    sdk_option_slot_mask = 255,
    sdk_option_field_shift = 8,
    sdk_option_field_mask = 15,
    sdk_option_index_shift = 12,
    sdk_option_heading = 5,
    sdk_ref_model = 253,
    sdk_ref_argument = 254,
    sdk_ref_row = 251,
    sdk_ref_scratch = 252,
    sdk_ref_local = 250,
    sdk_ref_argument_path = 249,
    sdk_ref_log = 248,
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
    sdk_event_drag = 10,
    sdk_event_route = 11,
    sdk_event_part = 12,
    sdk_event_rows = 13,
    sdk_event_across = 14,
    sdk_event_parts = 15,
    sdk_event_count = 16,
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
    sdk_edit_loss = 7,
    sdk_loss_none = 0,
    sdk_loss_cut = 1,
    sdk_loss_closed = 2,
    sdk_loss_unread = 3,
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
    uint32_t value;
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

typedef struct { uint32_t first; uint32_t shown; uint32_t count; } SdkRows;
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

enum {
    sdk_format_decimals_mask = 15,
    sdk_format_compact = 16,
    sdk_format_percent = 32,
};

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
    sdk_key_select_up = 36,
    sdk_key_select_down = 37,
    sdk_editor_masked = 1,
    sdk_editor_read_only = 2,
    sdk_editor_disabled = 4,
    sdk_editor_number = 8,
    sdk_editor_own_keys = 16,
    sdk_editor_limit_shift = 16,
    sdk_editor_date = 32,
    sdk_editor_time = 64,
    sdk_editor_lines = 128,
    sdk_editor_yields = 256,
    sdk_editor_decimal = 512,
};

enum {
    sdk_history_can_undo = 1,
    sdk_history_can_redo = 2,
};

enum {
    sdk_selection_multiple = 1,
    sdk_select_only = 1,
    sdk_select_toggle = 2,
    sdk_select_range = 3,
    sdk_select_all = 4,
    sdk_select_none = 5,
};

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

enum {
    sdk_variant_error = 16,
    sdk_rect_eases = 65536,
};

enum {
    sdk_opens_nothing = 0,
    sdk_opens_panel = 1,
    sdk_opens_menu = 2,
};

typedef struct { uint8_t *buffer; uint32_t capacity; uint32_t offset; } SdkTextSpan;
enum {
    sdk_ref_figure = 247,
    sdk_ref_required = 246,
    sdk_format_unsigned = 64,
};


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
