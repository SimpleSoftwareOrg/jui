#ifndef JUI_CORE_ENGINE_TESTS_KIT_H
#define JUI_CORE_ENGINE_TESTS_KIT_H

#include <stdint.h>

#include "core/engine/engine.h"

enum {
    kit_surface = 0
};

enum {
    kit_slot_root,
    kit_slot_slider,
    kit_slot_hidden
};

JuiApplyStatus kit_create(JuiEngine *engine);
JuiApplyStatus kit_delete(JuiEngine *engine);
JuiApplyStatus kit_metadata(JuiEngine *engine, const char *metadata);
JuiApplyStatus kit_component(JuiEngine *engine, uint32_t slot, const char *identifier, const char *type);
JuiApplyStatus kit_text(JuiEngine *engine, uint32_t slot, const char *key, const char *text);
JuiApplyStatus kit_number(JuiEngine *engine, uint32_t slot, const char *key, double number);
JuiApplyStatus kit_bound(JuiEngine *engine, uint32_t slot, const char *key, const char *path);
JuiApplyStatus kit_slot_bound(JuiEngine *engine, uint32_t slot, uint32_t key, const char *path);
JuiApplyStatus kit_slot_program(JuiEngine *engine, uint32_t slot, uint32_t key, JuiBytes bytes);
JuiApplyStatus kit_accessibility(JuiEngine *engine, uint32_t slot, const char *label, const char *description);
JuiApplyStatus kit_action(JuiEngine *engine, uint32_t slot, const char *name, const char *path);
typedef struct {
    uint32_t catalog;
    const char *name;
    const char *key;
    const char *value;
} KitCall;

JuiApplyStatus kit_call(JuiEngine *engine, uint32_t slot, const KitCall *call);
JuiApplyStatus kit_wrapped_call(JuiEngine *engine, uint32_t slot, const KitCall *call);
JuiApplyStatus kit_index(JuiEngine *engine, uint32_t slot, const char *key, uint32_t offset);
JuiApplyStatus kit_children(JuiEngine *engine, uint32_t slot, const uint32_t *children, uint32_t count);
JuiApplyStatus kit_child_at(JuiEngine *engine, uint32_t slot, const char *location, uint32_t child);
JuiApplyStatus kit_template(JuiEngine *engine, uint32_t slot, uint32_t item, const char *path);
JuiApplyStatus kit_data_text(JuiEngine *engine, const char *path, const char *text);
JuiApplyStatus kit_data_number(JuiEngine *engine, const char *path, double number);
JuiApplyStatus kit_data_flag(JuiEngine *engine, const char *path, uint32_t flag);
JuiApplyStatus kit_data_length(JuiEngine *engine, const char *path, uint32_t length);
JuiApplyStatus kit_data_delete(JuiEngine *engine, const char *path);
JuiApplyStatus kit_data_container(JuiEngine *engine, const char *path, uint32_t value);
JuiApplyStatus kit_pointer(JuiEngine *engine, uint32_t phase, uint32_t left, uint32_t top);
typedef struct {
    uint32_t left;
    uint32_t top;
    uint64_t time;
} KitPlace;

JuiApplyStatus kit_pointer_at(JuiEngine *engine, uint32_t phase, KitPlace place);
JuiApplyStatus kit_touch_at(JuiEngine *engine, uint32_t phase, KitPlace place);
JuiApplyStatus kit_click_at(JuiEngine *engine, KitPlace place);
JuiApplyStatus kit_right_press(JuiEngine *engine, uint32_t left, uint32_t top);
JuiApplyStatus kit_scroll(JuiEngine *engine, uint32_t left, uint32_t top, int32_t delta);
JuiApplyStatus kit_scroll_sideways(JuiEngine *engine, uint32_t left, uint32_t top, int32_t delta);
JuiApplyStatus kit_click(JuiEngine *engine, uint32_t left, uint32_t top);
JuiApplyStatus kit_viewport(JuiEngine *engine, uint32_t width, uint32_t height);
JuiApplyStatus kit_key(JuiEngine *engine, uint32_t usage, uint32_t modifiers);
JuiApplyStatus kit_key_at(JuiEngine *engine, uint32_t usage, bool repeated, uint64_t time);
JuiApplyStatus kit_key_held(JuiEngine *engine, uint32_t usage);
JuiApplyStatus kit_act_lost(JuiEngine *engine);
JuiApplyStatus kit_a11y(JuiEngine *engine, uint32_t node, uint32_t action);
JuiApplyStatus kit_type(JuiEngine *engine, const char *text);
JuiApplyStatus kit_route(JuiEngine *engine, const char *route);
JuiApplyStatus kit_frame(JuiEngine *engine, uint64_t wall);
JuiApplyStatus kit_tick(JuiEngine *engine, uint64_t time);
JuiApplyStatus kit_preferences(JuiEngine *engine, uint32_t motion, uint32_t scroll);
JuiApplyStatus kit_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, uint64_t hash);
typedef struct {
    uint64_t hash;
    const uint16_t *pairs;
    uint32_t types;
} KitHints;

JuiApplyStatus kit_hinted_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, KitHints hints);
typedef struct {
    uint64_t hash;
    const char *names;
    uint32_t length;
} KitListed;

JuiApplyStatus kit_listed_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, KitListed listed);
JuiApplyStatus kit_program(JuiEngine *engine, uint32_t slot, const char *key, JuiBytes program);
JuiApplyStatus kit_typed(JuiEngine *engine, uint32_t slot, uint32_t catalog, uint32_t type);
JuiApplyStatus kit_raw(JuiEngine *engine, const void *bytes, uint32_t length);

void kit_slider_screen(JuiEngine *engine);
uint32_t kit_node_of(const JuiEngine *engine, uint32_t slot);
uint32_t kit_first_item(const JuiEngine *engine, uint32_t node);
uint32_t kit_item_step(const JuiEngine *engine, uint32_t node);
int kit_text_is(JuiBytes bytes, const char *text);

#endif
