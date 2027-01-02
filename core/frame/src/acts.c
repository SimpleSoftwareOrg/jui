#include "core/frame/acts.h"

#include "context.h"
#include "rt/conv.h"

uint16_t jui_act_hash(JuiEngine *engine, uint32_t node) {
    uint32_t slot = jui_component_event(&engine->tables, engine->frame.row[node]);
    if (slot == 0) {
        return conv_low_u16(sdk_mark(node));
    }
    engine->routing.mute_refusal = true;
    JuiSpace space = jui_frame_payload(engine);
    JuiValue value;
    context_action_value(node, slot - 1, &value);
    uint32_t length = jui_expr_constant_raw(&engine->expr, &engine->data, &value, &space);
    return conv_low_u16(jui_bytes_hash((JuiBytes){space.bytes, length}));
}

bool jui_act_changed(JuiEngine *engine, uint32_t node) {
    const JuiMeant *meant = &engine->meant;
    bool here = engine->frame.row[node] == meant->place.row && engine->frame.item[node] == meant->place.item;
    return here && jui_act_hash(engine, node) != meant->act;
}

bool jui_act_refused(JuiEngine *engine, uint32_t node, bool sends) {
    bool changed = engine->meant.changed && (sends || jui_component_event(&engine->tables, engine->frame.row[node]) == 0);
    engine->meant.unsent = changed;
    if (changed) {
        jui_frame_say(engine, engine->frame.row[node], jui_said_changed);
    }
    return changed;
}
