#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

enum { forbidden_count = 3, decimal_base = 10, index_digits_cap = 9 };

static const char *const forbidden_segments[forbidden_count] = {"__proto__", "constructor", "prototype"};

VText model_segment(const Model *model) {
    VText text = {model->segment, model->segment_length};
    return text;
}

static bool escape_pair(VText path, uint32_t place) {
    bool known = place + 1 < path.length && (path.bytes[place + 1] == '0' || path.bytes[place + 1] == '1');
    return path.bytes[place] == '~' && known;
}

static uint8_t unescaped(VText path, uint32_t place) {
    if (!escape_pair(path, place)) {
        return path.bytes[place];
    }
    return path.bytes[place + 1] == '1' ? '/' : '~';
}

bool model_next_segment(Model *model, VText path, uint32_t *place) {
    if (*place >= path.length || path.bytes[*place] != '/') {
        return false;
    }
    uint32_t cursor = *place + 1;
    model->segment_length = 0;
    while (cursor < path.length && path.bytes[cursor] != '/' && model->segment_length < model_segment_bytes) {
        model->segment[model->segment_length] = unescaped(path, cursor);
        model->segment_length++;
        cursor += escape_pair(path, cursor) ? 2 : 1;
    }
    *place = cursor;
    return true;
}

static bool segment_index(const Model *model, uint32_t *index) {
    uint32_t value = 0;
    bool leading_zero = model->segment_length > 1 && model->segment[0] == '0';
    if (model->segment_length == 0 || model->segment_length > index_digits_cap || leading_zero) {
        return false;
    }
    for (uint32_t i = 0; i < model->segment_length; i++) {
        uint8_t byte = model->segment[i];
        if (byte < '0' || byte > '9') {
            return false;
        }
        value = value * decimal_base + byte - '0';
    }
    *index = value;
    return true;
}

static uint32_t step(const Model *model, uint32_t node) {
    const VTree *tree = &model->tree;
    uint32_t index = 0;
    if (node != 0 && tree->kind[node] == vtree_array) {
        return segment_index(model, &index) ? vtree_item(tree, node, index) : 0;
    }
    return vtree_member(tree, node, model_segment(model));
}

static void place_item(Model *model, uint32_t array, uint32_t value) {
    VTree *tree = &model->tree;
    uint32_t index = 0;
    if (!segment_index(model, &index)) {
        model->refused++;
        vtree_release(tree, value);
        return;
    }
    uint32_t existing = vtree_item(tree, array, index);
    if (existing != 0) {
        vtree_replace(tree, existing, value);
        return;
    }
    while (tree->count[array] < index && !tree->failed) {
        vtree_append(tree, array, vtree_add(tree, vtree_null));
    }
    vtree_append(tree, array, value);
}

static void place(Model *model, uint32_t parent, uint32_t value) {
    VTree *tree = &model->tree;
    if (parent != 0 && tree->kind[parent] == vtree_array) {
        place_item(model, parent, value);
        return;
    }
    if (parent == 0 || tree->kind[parent] != vtree_object) {
        model->refused++;
        vtree_release(tree, value);
        return;
    }
    vtree_set_key(tree, value, model_segment(model));
    vtree_put(tree, parent, value);
}

static uint32_t walk_to_parent(Model *model, uint32_t surface, VText path, uint32_t *place_out) {
    uint32_t node = model->data_root[surface];
    uint32_t cursor = 0;
    uint32_t last = 0;
    while (model_next_segment(model, path, &cursor)) {
        if (cursor >= path.length) {
            *place_out = last;
            return node;
        }
        node = step(model, node);
        last = cursor;
    }
    return 0;
}

static void replace_root(Model *model, uint32_t surface, uint32_t value) {
    vtree_release(&model->tree, model->data_root[surface]);
    model->data_root[surface] = value;
}

void model_write(Model *model, uint32_t surface, VText path, uint32_t value) {
    uint32_t last = 0;
    if (value == 0) {
        model->refused++;
        return;
    }
    if (path.length == 0) {
        replace_root(model, surface, value);
        return;
    }
    uint32_t parent = walk_to_parent(model, surface, path, &last);
    (void)model_next_segment(model, path, &last);
    place(model, parent, value);
}

void model_erase(Model *model, uint32_t surface, VText path) {
    uint32_t last = 0;
    if (path.length == 0) {
        replace_root(model, surface, vtree_add(&model->tree, vtree_object));
        return;
    }
    uint32_t parent = walk_to_parent(model, surface, path, &last);
    (void)model_next_segment(model, path, &last);
    uint32_t child = step(model, parent);
    if (child == 0) {
        model->refused++;
        return;
    }
    vtree_release(&model->tree, child);
}

static bool forbidden(const Model *model) {
    for (uint32_t i = 0; i < forbidden_count; i++) {
        if (vtree_same_text(model_segment(model), vtree_cstring(forbidden_segments[i]))) {
            return true;
        }
    }
    return false;
}

static bool only_slashes(VText pointer) {
    for (uint32_t i = 0; i < pointer.length; i++) {
        if (pointer.bytes[i] != '/') {
            return false;
        }
    }
    return true;
}

uint32_t model_data(Model *model, uint32_t surface, VText pointer, uint32_t *node) {
    uint32_t cursor = 0;
    uint32_t current = model->data_root[surface];
    if (only_slashes(pointer)) {
        *node = current;
        return current != 0 ? model_found : model_absent;
    }
    while (current != 0 && model_next_segment(model, pointer, &cursor)) {
        if (forbidden(model)) {
            return model_forbidden;
        }
        current = model->segment_length == 0 ? current : step(model, current);
    }
    *node = current;
    return current != 0 ? model_found : model_absent;
}
