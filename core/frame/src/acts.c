#include "core/frame/acts.h"

#include "context.h"

uint16_t jui_act_hash(JuiEngine *engine, uint32_t node) {
    uint32_t slot = jui_component_event(&engine->tables, engine->frame.row[node]);
    if (slot == 0) {
        return sdk_mark(node) & UINT16_MAX;
    }
    engine->routing.mute_refusal = true;
    JuiSpace space = jui_frame_payload(engine);
    uint32_t length = jui_expr_constant(&engine->expr, &engine->data, context_action_value(node, slot - 1), space);
    return jui_bytes_hash((JuiBytes){space.bytes, length}) & UINT16_MAX;
}

bool jui_act_changed(JuiEngine *engine, uint32_t node) {
    const JuiMeant *meant = &engine->meant;
    bool here = engine->frame.row[node] == meant->place.row && engine->frame.item[node] == meant->place.item;
    return here && jui_act_hash(engine, node) != meant->act;
}

bool jui_act_refused(JuiEngine *engine, uint32_t node, bool sends) {
    bool changed = engine->meant.changed && (sends || jui_component_event(&engine->tables, engine->frame.row[node]) == 0);
    engine->meant.unsent = changed;
    if (changed || engine->notices[engine->surface].said == jui_said_changed) {
        jui_frame_say(engine, engine->frame.row[node], changed ? jui_said_changed : jui_said_nothing);
    }
    return changed;
}
