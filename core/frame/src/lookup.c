#include "context.h"
#include <string.h>

enum {
    package_text_cap = 256
};

__attribute__((noinline)) uint32_t context_state_index_raw(const JuiItemStates *states, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < states->count; i++) {
        if (states->items[i].row == row && states->items[i].item == item) {
            return i;
        }
    }
    return jui_item_state_cap;
}

uint32_t context_state_kept(const JuiEngine *engine, uint32_t node, uint32_t bit) {
    const JuiItemStates *states = &engine->item_states;
    uint32_t index = context_state_index(states, (JuiPlace){engine->frame.row[node], engine->frame.item[node] ^ bit});
    return index < jui_item_state_cap ? states->items[index].value : 0;
}

void context_state_drop(JuiItemStates *states, uint32_t index) {
    states->count--;
    memmove(&states->items[index], &states->items[index + 1], (states->count - index) * sizeof states->items[0]);
    memmove(&states->anchors[index], &states->anchors[index + 1], (states->count - index) * sizeof states->anchors[0]);
}

JuiLocalText *context_local_for(uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiLocalTexts *texts = &engine->local_texts;
    for (uint32_t i = 0; i < texts->count; i++) {
        if (texts->texts[i].row == engine->frame.row[node] && texts->texts[i].item == engine->frame.item[node]) {
            return &texts->texts[i];
        }
    }
    return 0;
}

void context_member(JuiEngine *engine, const JuiValue *object, const char *key, JuiValue *value) {
    JuiBytes field = jui_bytes_of(key);
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_key_raw(&store, object, &field, value);
}

JuiA11y *context_a11y_entry(JuiFrame *frame, uint32_t node, bool labelled) {
    for (uint32_t i = frame->a11y_count; i > 0; i--) {
        if (frame->a11y[i - 1].node == node) {
            return &frame->a11y[i - 1];
        }
    }
    if (labelled) {
        sdk_a11y(node, sdk_role_group, sdk_slot_count);
    }
    bool added = labelled && frame->a11y_count > 0 && frame->a11y[frame->a11y_count - 1].node == node;
    return added ? &frame->a11y[frame->a11y_count - 1] : 0;
}

bool context_text_of_package(const SdkPackage *package, uint32_t index, JuiBytes *text) {
    if (package == 0 || index >= package->text_count || package->texts[index] == 0) {
        return false;
    }
    const char *chars = package->texts[index];
    uint32_t length = 0;
    while (length < package_text_cap && chars[length] != 0) {
        length++;
    }
    memcpy(&text->bytes, &chars, sizeof chars);
    text->length = length;
    return length < package_text_cap;
}
