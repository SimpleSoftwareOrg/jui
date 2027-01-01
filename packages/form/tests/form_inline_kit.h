#ifndef JUI_PACKAGES_FORM_TESTS_FORM_INLINE_KIT_H
#define JUI_PACKAGES_FORM_TESTS_FORM_INLINE_KIT_H

#include "core/engine/engine.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 256,
    form_kind = 6,
    item_kind = 7,
    layout_inline = 3,
    slot_root = 0,
    slot_form = 1,
    slot_item_base = 10,
    slot_field_base = 20,
    slot_button = 30,
    slot_button_text = 31,
    three_fields = 3,
    four_fields = 4,
    five_fields = 5,
    field_width = 240,
    inline_base_min = 120,
    base_font = 14,
    slot_row = 40,
    slot_row_button = 41,
    slot_row_text = 45,
    slot_option = 50,
    row_button_count = 3,
    select_kind = 0,
    option_kind = 1,
    auto_complete_kind = 2,
    date_range_kind = 3,
    money_input_kind = 5
};

typedef struct {
    uint32_t width;
    uint32_t scale;
    uint32_t count;
    const char *button_label;
    const char *error_text;
    uint32_t error_index;
} FormCase;

__attribute__((warn_unused_result)) JuiEngine *inline_engine(void);
void inline_start_page(uint32_t width, uint32_t height, uint32_t scale);
void inline_add_basic(uint32_t slot, const char *name, const char *type);
void inline_add_form(uint32_t slot, const char *name, uint32_t type);
void inline_set_children(uint32_t slot, const uint32_t *kids, uint32_t count);
void inline_set_text(uint32_t slot, uint32_t key, const char *key_name, const char *value);
void inline_set_number(uint32_t slot, uint32_t key, double value);
void inline_set_weight(uint32_t slot, double value);
void inline_set_bound(uint32_t slot, uint32_t key, const char *key_name, const char *path);
void inline_write_data(const char *path, const char *value);
void inline_write_empty_array(const char *path);
__attribute__((warn_unused_result)) uint32_t inline_row_of(uint32_t slot);
__attribute__((warn_unused_result)) uint32_t inline_node_of(uint32_t slot);
void inline_send_key(uint32_t named);
void inline_add_labeled_field(uint32_t index, const char *label, const char *path, const char *error);
void inline_add_button(const char *label);
void inline_open_form(uint32_t width, uint32_t height, uint32_t scale);
void inline_finish_form(const uint32_t *kids, uint32_t count);
void inline_build_fields_form(FormCase spec);

#endif
