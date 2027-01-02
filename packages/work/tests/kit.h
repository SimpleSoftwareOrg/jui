#ifndef JUI_PACKAGES_WORK_TESTS_KIT_H
#define JUI_PACKAGES_WORK_TESTS_KIT_H

#include "core/engine/engine.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "records/records.h"

enum {
    buf_bytes = 32768, prog_bytes = 256, basic_cat = 0, work_cat = 1, slot_root = 0, slot_btn = 1, slot_btn_text = 2, slot_palette = 3,
    view_wide = 800, view_high = 600, ms_us = 1000, settle_ms = 250, short_ms = 50, again_ms = 600, bound_all = 4,
    key_enter = records_key_named_base + records_named_enter, key_escape = records_key_named_base + records_named_escape,
    key_down = records_key_named_base + records_named_arrow_down, key_page_down = records_key_named_base + records_named_page_down,
    key_tab = records_key_named_base + records_named_tab, key_up = records_key_named_base + records_named_arrow_up,
    key_home = records_key_named_base + records_named_home, key_end = records_key_named_base + records_named_end,
    key_left = records_key_named_base + records_named_arrow_left, key_right = records_key_named_base + records_named_arrow_right
};
typedef struct { const char *key, *label, *note, *group, *keys, *sign; } RowSpec;

extern JuiEngine engine;
extern uint32_t failures;

void put_bound(uint32_t slot, const char *path);
void data_kind(const char *path, uint32_t value);
void data_bool(const char *path, bool flag);
void data_text(const char *path, const char *text);
void data_rows(const RowSpec *rows, uint32_t count);
void data_numbered_rows(uint32_t count);
void frame_at(uint32_t add_ms);
void send_key(uint32_t code, uint32_t mods);
void send_text(uint32_t phase, const char *text);
void send_pointer(uint32_t phase, uint32_t left, uint32_t top);
void setup_scene(bool opened, const char *query);
__attribute__((warn_unused_result)) bool data_flag(const char *path);
__attribute__((warn_unused_result)) bool data_is_text(const char *path, const char *wanted);
__attribute__((warn_unused_result)) bool draws_text(const char *wanted);
__attribute__((warn_unused_result)) uint32_t action_count(const char *last_has);
__attribute__((warn_unused_result)) const JuiDraw *find_draw_text(const char *wanted);
__attribute__((warn_unused_result)) uint32_t count_role(uint32_t role);
__attribute__((warn_unused_result)) const JuiA11yRow *find_role(uint32_t role, uint32_t index);
__attribute__((warn_unused_result)) JuiBytes row_name(const JuiA11yRow *row);
__attribute__((warn_unused_result)) bool bytes_are(JuiBytes got, const char *wanted);
void setup_wide(bool bind_chosen, uint32_t width, const char *query);

#endif
