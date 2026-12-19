#include "parts.h"

#include "core/components/basic/basic.h"

enum {
    upper_a = 'A',
    upper_z = 'Z',
    letter_case = 'a' - 'A',
    chord_bits = records_modifier_shift | records_modifier_control | records_modifier_alt | records_modifier_meta,
    command_bits = records_modifier_control | records_modifier_alt | records_modifier_meta
};

void shortcut_register(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    if (basic && jui_component_kind(&engine->tables, row) == jui_basic_button && jui_component_field(&engine->tables, row, parts_button_shortcut).length > 0) {
        sdk_shortcut(node, parts_button_shortcut);
    }
}

static uint32_t effective(const JuiEngine *engine, uint32_t modifiers) {
    if ((modifiers & jui_shortcut_primary) == 0) {
        return modifiers;
    }
    return (modifiers - jui_shortcut_primary) | engine->primary_modifier;
}

static uint32_t common_depth(const JuiFrame *frame, uint32_t node, uint32_t focused) {
    for (uint32_t depth = 0; focused != jui_row_none && node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        if (jui_frame_within(frame, focused, node)) {
            return frame->depth[node] + 1;
        }
        node = frame->parent[node];
    }
    return 0;
}

static bool matches(const JuiEngine *engine, const JuiShortcut *shortcut, uint32_t code, uint32_t modifiers) {
    return shortcut->code == code && effective(engine, shortcut->modifiers) == modifiers && !jui_frame_hidden(&engine->frame, shortcut->node) &&
           scopes_allow(engine, shortcut->node);
}

static uint32_t best_shortcut(const JuiEngine *engine, uint32_t code, uint32_t modifiers, uint32_t focused) {
    const JuiFrame *frame = &engine->frame;
    uint32_t best = jui_row_none;
    uint32_t best_depth = 0;
    for (uint32_t i = 0; i < frame->shortcut_count; i++) {
        uint32_t depth = common_depth(frame, frame->shortcuts[i].node, focused);
        if (matches(engine, &frame->shortcuts[i], code, modifiers) && (best == jui_row_none || depth >= best_depth)) {
            best = i;
            best_depth = depth;
        }
    }
    return best;
}

bool shortcut_key(JuiEngine *engine, const RecordsKey *key, uint32_t mapped) {
    jui_frame_enter(engine);
    uint32_t index = parts_focused_target(engine);
    uint32_t focused = index != jui_row_none ? engine->frame.targets[index].node : jui_row_none;
    uint32_t modifiers = key->modifiers & chord_bits;
    bool editing = jui_frame_editor_at(engine, focused);
    if (editing && (mapped != 0 || (modifiers & command_bits) == 0)) {
        return false;
    }
    uint32_t code = key->code >= upper_a && key->code <= upper_z ? key->code + letter_case : key->code;
    uint32_t best = best_shortcut(engine, code, modifiers, focused);
    if (best == jui_row_none) {
        return false;
    }
    uint32_t used = parts_bubble(engine, engine->frame.shortcuts[best].node, sdk_event_key, sdk_key_enter);
    (void)used;
    return true;
}
