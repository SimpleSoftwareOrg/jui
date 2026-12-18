#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

uint32_t model_slot(Model *model, uint32_t slot) {
    uint32_t node = vtree_add(&model->tree, vtree_slot);
    if (node != 0) {
        model->tree.number[node] = slot;
        model->tree.text_start[node] = slot;
    }
    return node;
}

static uint32_t ident_node(const Model *model, uint32_t slot) {
    return vtree_member(&model->tree, model->component[slot], vtree_cstring("id"));
}

static void resolve(Model *model, uint32_t node) {
    VTree *tree = &model->tree;
    uint32_t slot = tree->text_start[node];
    uint32_t ident = slot < records_cap_component && model->component[slot] != 0 ? ident_node(model, slot) : 0;
    if (ident != 0) {
        tree->kind[node] = vtree_string;
        tree->text_start[node] = tree->text_start[ident];
        tree->text_length[node] = tree->text_length[ident];
    }
}

static void resolve_slots(Model *model) {
    for (uint32_t node = 1; node < model->tree.high_water; node++) {
        if (model->tree.kind[node] == vtree_slot) {
            resolve(model, node);
        }
    }
}

uint32_t model_component(Model *model, uint32_t surface, VText ident) {
    resolve_slots(model);
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        if (model->owner[slot] == surface && vtree_same_text(vtree_text(&model->tree, ident_node(model, slot)), ident)) {
            return model->component[slot];
        }
    }
    return 0;
}

uint32_t model_component_count(const Model *model, uint32_t surface) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        count += model->owner[slot] == surface ? 1 : 0;
    }
    return count;
}
