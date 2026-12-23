#ifndef JUI_CORE_SDK_SDK_H
#define JUI_CORE_SDK_SDK_H

#include <stdint.h>

#include "core/sdk/sdk_types.h"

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
uint64_t sdk_identity(SdkNode node);
uint32_t sdk_content_revision(void);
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
void sdk_scroller(SdkNode node, uint32_t axis);
void sdk_drag_area(SdkNode node, SdkPoint point, SdkSize size);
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
SdkPoint sdk_hover_point(SdkNode node);
void sdk_hover_takes(SdkNode node, uint32_t press);
uint32_t sdk_pressed(SdkNode node);
uint32_t sdk_check_failed(SdkNode node, uint32_t slot);
uint32_t sdk_check_notes(SdkNode node);
uint32_t sdk_check_note(SdkNode node, uint32_t index);
uint32_t sdk_argument(uint32_t text);
uint32_t sdk_model(uint32_t text);
uint32_t sdk_argument_path(uint32_t text);
void sdk_write_text(SdkNode node, uint32_t target, uint32_t source);
void sdk_list_push(SdkNode node, uint32_t target, uint32_t source);
uint32_t sdk_list_pop(SdkNode node, uint32_t target, uint32_t into);
enum {
    sdk_fit_fill = 0,
    sdk_fit_contain = 1,
    sdk_fit_cover = 2,
    sdk_fit_none = 4,
    sdk_fit_scale_down = 5,
    sdk_fit_shift = 16
};

void sdk_image(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);
void sdk_overlay(SdkNode node, uint32_t layer);
uint32_t sdk_covered(SdkPoint point, SdkSize size);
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
uint32_t sdk_path_point(SdkPoint point);
void sdk_stroke(uint32_t first, uint32_t count, uint32_t colour, uint32_t pen);
void sdk_fill(uint32_t first, uint32_t count, uint32_t colour);
void sdk_area(uint32_t first, uint32_t count, uint32_t baseline, uint32_t colour);
void sdk_arc(SdkPoint centre, uint32_t radii, uint32_t turns, uint32_t colour);
void sdk_layer(SdkNode node);
uint32_t sdk_list_count(SdkNode node, uint32_t slot);
int32_t sdk_list_value(SdkNode node, uint32_t slot, uint32_t index);
SdkSize sdk_value_size(int32_t value, uint32_t format, uint32_t style);
void sdk_value_draw(int32_t value, uint32_t format, SdkPoint point, uint32_t style);
SdkSize sdk_item_size(SdkNode node, uint32_t item, uint32_t style);
void sdk_item_draw(SdkNode node, uint32_t item, SdkPoint point, uint32_t style);
void sdk_text_editor(SdkNode node, uint32_t slot, uint32_t flags);
uint32_t sdk_undo(SdkNode node);
uint32_t sdk_redo(SdkNode node);
uint32_t sdk_history(SdkNode node);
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
uint32_t sdk_modifiers(void);
void sdk_escape_target(SdkNode node);
void sdk_key_editor(SdkNode node, uint32_t flags);
void sdk_disable(SdkNode node);
uint32_t sdk_disabled(SdkNode node);
void sdk_a11y_name_from(SdkNode node, SdkNode source, uint32_t slot);
void sdk_a11y_hint(SdkNode node, uint32_t flags, SdkNode source, uint32_t slot);
void sdk_a11y_child_state(SdkNode child, uint32_t flags);
uint32_t sdk_save_begin(SdkNode node, uint32_t slot, uint32_t mime);
uint32_t sdk_save_write(SdkNode node, uint32_t slot);
void sdk_save_end(void);
void sdk_route_changed(SdkNode node, uint32_t slot, uint32_t how);
uint32_t sdk_text_copy(SdkNode node, uint32_t slot, const SdkTextSpan *span);
void sdk_text_draw_width(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style_width);
uint32_t sdk_today(void);
uint32_t sdk_elapsed_ms(SdkNode node, uint32_t slot);
uint32_t sdk_log_count(SdkNode node);
uint32_t sdk_log_dropped(SdkNode node);
uint32_t sdk_log_line(SdkNode node, uint32_t index);

#endif
