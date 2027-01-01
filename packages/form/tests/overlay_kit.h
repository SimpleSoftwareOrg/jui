#ifndef JUI_PACKAGES_FORM_TESTS_OVERLAY_KIT_H
#define JUI_PACKAGES_FORM_TESTS_OVERLAY_KIT_H

#include "core/a11y/a11y.h"
#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "packages/form/form.h"
#include "records/records.h"

enum {
    ok_form_slot = 1,
    ok_overlay_slot = 2,
    ok_dialog_kind = 0,
    ok_dialog_title = 0,
    ok_dialog_open = 1,
    ok_select_kind = 0,
    ok_when_kind = 9,
    ok_slot_root = 0,
    ok_slot_after = 1,
    ok_slot_after_text = 2,
    ok_slot_field = 3,
    ok_slot_extra = 4,
    ok_slot_button = 5,
    ok_slot_button_text = 6,
    ok_slot_card = 7,
    ok_slot_card_text = 8,
    ok_slot_dialog = 9,
    ok_slot_select = 10,
    ok_slot_option = 11,
    ok_slot_opener = 12,
    ok_slot_inner = 13,
    ok_select_label = 0,
    ok_select_value = 1,
    ok_select_open = 4,
    ok_option_label = 0,
    ok_option_value = 1,
    ok_when_label = 0,
    ok_when_value = 1,
    ok_when_time = 2,
    ok_when_min = 3,
    ok_when_max = 4,
    ok_when_step = 5,
    ok_when_open = 9,
    ok_buffer_bytes = 1024,
    ok_program_bytes = 128,
    ok_width_narrow = 320,
    ok_width_phone = 390,
    ok_width_wide = 1280,
    ok_tall_page = 700,
    ok_short_page = 400,
    ok_scale_normal = 100,
    ok_scale_double = 200,
    ok_day_cap = 128,
    ok_text_cap = 64,
    ok_halves = 2,
    ok_hit_inset = 4,
    ok_row_pad = 8,
    ok_edge_inset = 20,
    ok_finger_step = 30,
    ok_wheel_step = 60,
    ok_event_step_us = 10000
};

typedef struct {
    uint32_t node_id;
    uint32_t parent_id;
    uint32_t role;
    uint32_t flags;
    int32_t top;
    int32_t height;
    char name[ok_text_cap];
    char value[ok_text_cap];
} OkMirrorItem;

typedef struct {
    JuiEngine engine;
    JuiA11yMirror mirror;
    OkMirrorItem items[ok_day_cap];
    uint32_t item_count;
    _Alignas(8) uint8_t buffer[ok_buffer_bytes];
    RecordsProgramWriter program_writer;
    uint32_t sequence;
    uint32_t active_slot;
} OkState;

extern OkState ok_state;

void ok_start(uint32_t width, uint32_t height, uint32_t text_scale);
void ok_add_basic(uint32_t slot, const char *type);
void ok_add_form(uint32_t slot, const char *name, uint32_t type);
void ok_add_when(uint32_t slot, const char *name, const char *value_path, const char *open_path);
void ok_add_dialog(uint32_t slot, const char *title);
void ok_set_kids(uint32_t slot, const uint32_t *kids, uint32_t count);
void ok_prop_text(uint32_t key, const char *text);
void ok_prop_bool(uint32_t key, bool value);
void ok_prop_num(uint32_t key, int32_t value);
void ok_prop_weight(int32_t value);
void ok_prop_path(uint32_t key, const char *path);
void ok_prop_action(const char *name);
void ok_set_text(const char *path, const char *text);
void ok_set_bool(const char *path, bool flag);
__attribute__((warn_unused_result)) bool ok_data_flag(const char *path);
__attribute__((warn_unused_result)) bool ok_data_is(const char *path, const char *wanted);
void ok_pointer(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons);
void ok_scroll_wheel(uint32_t left, uint32_t top, int32_t delta_y);
void ok_click(uint32_t left, uint32_t top);
void ok_key_code(uint32_t code);
void ok_key_named(uint32_t named);
void ok_key_back(uint32_t named);
void ok_add_button(uint32_t slot, uint32_t text_slot, const char *action);
void ok_add_tall_card(uint32_t slot, uint32_t text_slot);
__attribute__((warn_unused_result)) uint32_t ok_node_of(uint32_t slot);
__attribute__((warn_unused_result)) uint32_t ok_pane_of(uint32_t slot);
__attribute__((warn_unused_result)) const JuiA11yRow *ok_find_row(const char *wanted);
void ok_drag_panel_up(uint32_t overlay_index);
void ok_collect_mirror(void);
void ok_activate_row(const JuiA11yRow *row);
__attribute__((warn_unused_result)) const OkMirrorItem *ok_mirror_named(const char *wanted);
__attribute__((warn_unused_result)) uint32_t ok_mirror_count(const char *wanted);
__attribute__((warn_unused_result)) bool ok_under_id(const OkMirrorItem *item, uint32_t target_id);
__attribute__((warn_unused_result)) bool ok_text_is(uint32_t offset, uint32_t length, const char *wanted);

#endif
