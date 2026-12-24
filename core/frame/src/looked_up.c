#include "context.h"

JuiItemState context_state_kept(const JuiEngine *engine, uint32_t node, uint32_t bit) {
    JuiPlace place = {engine->frame.row[node], engine->frame.item[node] ^ bit};
    uint32_t index = context_state_index(&engine->item_states, place);
    return index < jui_item_state_cap ? engine->item_states.items[index] : (JuiItemState){place.row, place.item, 0};
}

void context_states_drop(JuiEngine *engine, uint32_t surface, uint32_t row) {
    JuiItemStates *states = &engine->item_states;
    uint32_t i = 0;
    while (i < states->count) {
        uint32_t own = states->items[i].row;
        if (own == row || jui_component_surface(&engine->tables, own) == surface) {
            context_state_drop(states, i);
        } else {
            i++;
        }
    }
}

JuiBytes context_member_text(JuiEngine *engine, const JuiValue *object, const char *key) {
    JuiBytes text = {0, 0};
    JuiValue value = context_member(engine, object, key);
    if (value.type == jui_type_absent || jui_expr_text(&engine->expr, value, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

static const SdkPackage *node_package(const JuiEngine *engine, uint32_t node) {
    uint32_t catalog = jui_component_catalog(&engine->tables, engine->frame.row[node]);
    bool loaded = catalog > jui_catalog_basic && catalog < jui_catalog_count;
    return loaded ? engine->packages[catalog - jui_catalog_basic - 1] : 0;
}

bool context_reference_text(uint32_t node, uint32_t reference, JuiBytes *text) {
    JuiEngine *engine = context_engine();
    const SdkPackage *package = engine->call_package != 0 ? engine->call_package : node_package(engine, node);
    return context_text_of_package(package, reference >> sdk_option_index_shift, text);
}
