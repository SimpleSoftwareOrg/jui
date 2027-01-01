#ifndef JUI_PACKAGES_NAV_TESTS_KIT_H
#define JUI_PACKAGES_NAV_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"
#include "core/sdk/sdk.h"

extern JuiEngine kit_engine;
extern uint32_t kit_refused;

void kit_setup_tree(uint32_t width, uint32_t height);
void kit_add_basic(uint32_t component, const char *type);
void kit_add_nav(uint32_t component, uint32_t kind);
void kit_set_children(uint32_t parent, const uint32_t *kids, uint32_t count);
void kit_set_child(uint32_t parent, const uint32_t *kid);
void kit_set_template(uint32_t parent, uint32_t item, const char *path);
void kit_add_text(uint32_t component, const char *words);
void kit_set_text_scale(uint32_t percent);
void kit_press_key(uint32_t code);
void kit_put_array(const char *path);
void kit_set_text(uint32_t component, uint32_t slot, const char *text);
void kit_set_named_text(uint32_t component, const char *name, const char *text);
void kit_set_named_flag(uint32_t component, const char *name, bool value);
void kit_set_num(uint32_t component, uint32_t slot, double value);
void kit_set_flag(uint32_t component, uint32_t slot, bool value);
void kit_set_bound(uint32_t component, uint32_t slot, const char *path);
void kit_put_data(const char *path, const char *text);
void kit_set_viewport(uint32_t width, uint32_t height);
void kit_add_item(uint32_t component, const char *label, const char *route, uint32_t icon);
__attribute__((warn_unused_result)) uint32_t kit_node_for(uint32_t slot);
__attribute__((warn_unused_result)) const JuiDraw *kit_find_text(uint32_t node, const char *text);
__attribute__((warn_unused_result)) uint32_t kit_words_end(uint32_t node, const JuiDraw *other);
__attribute__((warn_unused_result)) const JuiDraw *kit_find_rect(uint32_t node, uint32_t box);
__attribute__((warn_unused_result)) const JuiDraw *kit_find_icon(uint32_t node, uint32_t icon);
__attribute__((warn_unused_result)) bool kit_description_is(uint32_t node, const char *wanted);
__attribute__((warn_unused_result)) bool kit_has_a11y_flag(uint32_t node, uint32_t flag);
__attribute__((warn_unused_result)) bool kit_has_a11y(uint32_t node);
__attribute__((warn_unused_result)) bool kit_unnamed_group(uint32_t node);
__attribute__((warn_unused_result)) bool kit_a11y_is(uint32_t node, uint32_t role, const char *wanted);
__attribute__((warn_unused_result)) const JuiDraw *kit_any_text(uint32_t node);
__attribute__((warn_unused_result)) uint32_t kit_drawer_scene(uint32_t height, bool dense);
__attribute__((warn_unused_result)) uint32_t kit_bar_scene(uint32_t width, const char *route);
void kit_panes_rows_scene(uint32_t width);
__attribute__((warn_unused_result)) uint32_t kit_panes_row(uint32_t item);
__attribute__((warn_unused_result)) uint32_t kit_panes_detail_row(uint32_t item);
__attribute__((warn_unused_result)) bool kit_any_box(uint32_t box);

#endif
