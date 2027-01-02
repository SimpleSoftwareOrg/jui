#ifndef JUI_PACKAGES_FORM_TESTS_MONTH_KIT_H
#define JUI_PACKAGES_FORM_TESTS_MONTH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum {
    month_entry_type = 8,
    month_entry_day = 0,
    month_entry_text = 1,
    month_empty_text = 12,
    month_marked = 5,
    month_month = 2,
    month_least = 8,
    month_most = 9,
    month_first_day = 10,
    month_today = 11,
    month_days = 13
};

typedef struct {
    const char *day; const char *text; const char *time;
    const char *state; const char *tone; bool main; bool acts;
} MonthEntry;

extern JuiEngine month_engine;

void month_set_viewport(uint32_t width, uint32_t height, uint32_t scale);
void month_start_calendar(uint32_t width, uint32_t scale);
void month_add_component(uint32_t slot, uint32_t type, const char *name);
void month_prop_text(uint32_t key, const char *text);
void month_prop_number(uint32_t key, int32_t value);
void month_prop_bind(uint32_t key, const char *path);
void month_prop_action(const char *name);
void month_use_root(void);
void month_data_text(const char *path, const char *text);
void month_data_list(const char *path);
void month_attach(uint32_t slot);
void month_add_entry(uint32_t slot, MonthEntry spec);
void month_attach_children(void);
void month_setup_root(const char *day, const char *month, const char *today);
void month_start_boxes(const char *day, const char *today);
void month_add_main(uint32_t slot, const char *day, const char *text);
void month_add_side(uint32_t slot, const char *day, const char *text, const char *tone);
void month_tap_point(uint32_t left, uint32_t top);
void month_activate(const JuiA11yRow *entry);
__attribute__((warn_unused_result)) uint32_t month_node_of(uint32_t slot);
__attribute__((warn_unused_result)) const JuiA11yRow *month_cell_at(uint32_t row, uint32_t column);
__attribute__((warn_unused_result)) JuiBytes month_row_name(const JuiA11yRow *entry);
__attribute__((warn_unused_result)) bool month_has_bytes(JuiBytes haystack, const char *needle);
__attribute__((warn_unused_result)) bool month_draw_contains(const char *needle);
__attribute__((warn_unused_result)) uint32_t month_style_of(const JuiA11yRow *cell, const char *needle);
__attribute__((warn_unused_result)) uint32_t month_tone_of(const JuiA11yRow *cell, const char *needle);
__attribute__((warn_unused_result)) uint32_t month_top_of(const char *needle);
__attribute__((warn_unused_result)) bool month_draw_inside(const JuiA11yRow *cell, uint32_t kind);
__attribute__((warn_unused_result)) bool month_has_rect(const JuiA11yRow *cell, uint32_t style);
__attribute__((warn_unused_result)) uint32_t month_rect_count(const JuiA11yRow *cell, uint32_t style);
__attribute__((warn_unused_result)) bool month_rect_away(const JuiA11yRow *cell, uint32_t style);
__attribute__((warn_unused_result)) bool month_text_fits(const JuiA11yRow *cell);
__attribute__((warn_unused_result)) bool month_has_icon(const JuiA11yRow *cell);
__attribute__((warn_unused_result)) bool month_cell_reads(uint32_t row, uint32_t column, const char *expected);
__attribute__((warn_unused_result)) bool month_entry_reads(uint32_t index, uint32_t role, const char *expected);

#endif
