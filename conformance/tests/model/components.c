#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

enum { attribute_count = 4, live_count = 3 };

static const char *const attribute_names[attribute_count] = {"label", "description", "live", "hidden"};
static const char *const live_names[live_count] = {"off", "polite", "assertive"};
static const double live_numbers[live_count] = {records_live_off, records_live_polite, records_live_assertive};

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

bool model_attribute(uint32_t key) {
    return key >= records_accessibility_label && key < records_accessibility_label + attribute_count;
}

static uint32_t live_text(Model *model, uint32_t value) {
    VTree *tree = &model->tree;
    for (uint32_t i = 0; i < live_count; i++) {
        if (tree->kind[value] == vtree_number && tree->number[value] == live_numbers[i]) {
            vtree_release(tree, value);
            return vtree_add_text(tree, vtree_string, vtree_cstring(live_names[i]));
        }
    }
    return value;
}

void model_accessibility(Model *model, uint32_t object, uint32_t key, uint32_t value) {
    VTree *tree = &model->tree;
    uint32_t holder = vtree_member(tree, object, vtree_cstring("@accessibility"));
    if (holder == 0) {
        holder = vtree_add(tree, vtree_object);
        model_member(model, object, "@accessibility", holder);
    }
    uint32_t attribute = key == records_accessibility_live ? live_text(model, value) : value;
    if (holder == 0 || attribute == 0) {
        model->refused++;
        vtree_release(tree, attribute);
        return;
    }
    model_member(model, holder, attribute_names[key - records_accessibility_label], attribute);
}
