#ifndef JUI_CORE_ENGINE_TESTS_ROW_KEYS_KIT_H
#define JUI_CORE_ENGINE_TESTS_ROW_KEYS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_third,
    slot_fourth,
    slot_word,
    slot_label,
    slot_group,
    slot_other_group,
    slot_field,
    slot_list,
    slot_detail,
    slot_row,
    slot_detail_row,
    slot_panes,
    slot_menu,
    slot_opener,
    slot_above,
    slot_below,
    view_width = 400,
    view_height = 200,
    short_height = 48,
    tall_height = 600,
    item_count = 200,
    steps = 40,
    key_tab = records_key_named_base + records_named_tab,
    key_enter = records_key_named_base + records_named_enter,
    key_up = records_key_named_base + records_named_arrow_up,
    key_down = records_key_named_base + records_named_arrow_down,
    key_home = records_key_named_base + records_named_home,
    key_end = records_key_named_base + records_named_end
};

extern JuiEngine engine;

void words(uint32_t slot, const char *name, const char *text);
void begin(uint32_t height);
void group(uint32_t slot, const char *kind, const uint32_t *children, uint32_t count);
void column(uint32_t slot, const uint32_t *children, uint32_t count);
void press(uint32_t usage, uint32_t modifiers);
bool on_node(uint32_t node);
bool is_on(uint32_t slot);
void templated(uint32_t list, uint32_t row, const char *items);
void templated_rows(uint32_t list, uint32_t row, const char *items, uint32_t count);
uint32_t holder_of_focus(void);
void long_list(void);
uint32_t focused_index(void);

#endif
