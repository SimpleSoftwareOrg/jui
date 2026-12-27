#include "core/data/data.h"

#include "path.h"
#include "tree.h"

typedef struct {
    JuiData *data;
    bool erase;
    bool insert;
    JuiDataStatus status;
    uint32_t created;
    uint32_t changed;
    JuiKind kind_before;
    uint32_t count_before;
} Writer;

static Writer writer_on(JuiData *data, bool erase, bool insert) {
    Writer writer = {data, erase, insert, jui_data_ok, jui_data_none, jui_data_none, jui_kind_absent, 0};
    return writer;
}

static void before_change(Writer *writer, uint32_t node) {
    if (writer->changed == jui_data_none) {
        writer->changed = node;
        writer->kind_before = writer->data->kind[node];
        writer->count_before = writer->data->count[node];
    }
}

static void take_back(const Writer *writer) {
    JuiData *data = writer->data;
    if (writer->created != jui_data_none) {
        tree_unlink(data, writer->created);
        tree_free(data, writer->created);
    }
    if (writer->changed != jui_data_none) {
        data->kind[writer->changed] = writer->kind_before;
        data->count[writer->changed] = writer->count_before;
    }
}

static bool is_container(const JuiData *data, uint32_t node) {
    return data->kind[node] == jui_kind_object || data->kind[node] == jui_kind_array;
}

static JuiDataStatus attach_new(JuiData *data, uint32_t container, JuiBytes segment, uint32_t node) {
    if (data->kind[container] == jui_kind_array) {
        if (!path_index_below(segment, &data->slot[node], tree_index_limit(data, container))) {
            return jui_data_invalid;
        }
        tree_insert(data, container, node);
        return jui_data_ok;
    }
    uint32_t length = 0;
    if (!path_decode(segment, data->path_text, jui_data_path_bytes, &length)) {
        return jui_data_invalid;
    }
    JuiBytes key = {data->path_text, length};
    if (!tree_set_key(data, node, key)) {
        return jui_data_full;
    }
    tree_insert(data, container, node);
    return jui_data_ok;
}

static JuiKind container_for(JuiBytes following) {
    uint32_t index = 0;
    return path_index(following, &index) ? jui_kind_array : jui_kind_object;
}

static uint32_t create_child(Writer *writer, uint32_t node, JuiBytes segment, JuiBytes following) {
    JuiData *data = writer->data;
    JuiDataStatus *status = &writer->status;
    uint32_t child = tree_alloc(data, container_for(following));
    if (child == jui_data_none) {
        *status = jui_data_full;
        return jui_data_none;
    }
    before_change(writer, node);
    *status = attach_new(data, node, segment, child);
    if (*status != jui_data_ok) {
        tree_free(data, child);
        return jui_data_none;
    }
    writer->created = writer->created == jui_data_none ? child : writer->created;
    return child;
}

static uint32_t step_write(Writer *writer, uint32_t node, JuiBytes segment, JuiBytes following) {
    JuiData *data = writer->data;
    if (path_forbidden(segment) || !is_container(data, node)) {
        writer->status = writer->erase ? jui_data_unchanged : jui_data_invalid;
        return jui_data_none;
    }
    uint32_t child = tree_step(data, node, segment);
    if (child == jui_data_none && writer->erase) {
        writer->status = jui_data_unchanged;
        return jui_data_none;
    }
    if (child == jui_data_none) {
        return create_child(writer, node, segment, following);
    }
    if (data->kind[child] == jui_kind_null) {
        before_change(writer, child);
        data->kind[child] = container_for(following);
    }
    return child;
}

static uint32_t descend(Writer *writer, uint32_t root, JuiBytes path, JuiBytes *last) {
    uint32_t offset = 0;
    JuiBytes segment = {0, 0};
    JuiBytes following = {0, 0};
    uint32_t node = root;
    bool more = path_next(path, &offset, &segment);
    while (more && node != jui_data_none) {
        uint32_t probe = offset;
        if (!path_next(path, &probe, &following)) {
            *last = segment;
            return node;
        }
        node = step_write(writer, node, segment, following);
        segment = following;
        offset = probe;
    }
    return jui_data_none;
}

static inline uint32_t open_array_parent(const JuiData *data, uint32_t node) {
    uint32_t parent = node < jui_data_node_cap && data->kind[node] != jui_kind_absent ? data->parent[node] : jui_data_none;
    return parent != jui_data_none && data->kind[parent] == jui_kind_array && data->number[parent].scale == 0 ? parent : jui_data_none;
}

static inline bool can_shift_up(const JuiData *data, uint32_t node) {
    uint32_t last = node;
    while (data->next[last] != jui_data_none) {
        last = data->next[last];
    }
    return data->slot[last] < jui_data_index_limit;
}

__attribute__((noinline, minsize)) static JuiDataStatus shift_one(JuiData *data, uint32_t node, bool cut) {
    uint32_t parent = open_array_parent(data, node);
    if (parent == jui_data_none || (!cut && !can_shift_up(data, node))) {
        return jui_data_invalid;
    }
    uint32_t delta = cut ? (uint32_t)-1 : 1u;
    for (uint32_t cur = cut ? data->next[node] : node; cur != jui_data_none; cur = data->next[cur]) {
        data->slot[cur] += delta;
    }
    data->count[parent] += delta;
    if (cut) {
        tree_unlink(data, node);
        tree_free(data, node);
    }
    return jui_data_ok;
}

JuiDataStatus jui_data_shift(JuiData *data, uint32_t node, int32_t step) {
    uint32_t parent = open_array_parent(data, node);
    if (parent == jui_data_none) {
        return jui_data_invalid;
    }
    uint32_t last = node;
    while (data->next[last] != jui_data_none) {
        last = data->next[last];
    }
    if (data->slot[step < 0 ? node : last] + (uint32_t)step > jui_data_index_limit) {
        return jui_data_invalid;
    }
    for (uint32_t cur = node; cur != jui_data_none; cur = data->next[cur]) {
        data->slot[cur] += (uint32_t)step;
    }
    data->count[parent] += (uint32_t)step;
    return jui_data_ok;
}

JuiDataStatus jui_data_cut(JuiData *data, uint32_t node) {
    return shift_one(data, node, true);
}

static JuiDataStatus erase_last(JuiData *data, uint32_t container, JuiBytes segment, bool cut) {
    uint32_t existing = is_container(data, container) ? tree_step(data, container, segment) : jui_data_none;
    if (existing == jui_data_none) {
        return jui_data_unchanged;
    }
    JuiDataStatus status = cut || data->next[existing] == jui_data_none ? shift_one(data, existing, true) : jui_data_invalid;
    if (status == jui_data_ok || cut) {
        return status;
    }
    tree_unlink(data, existing);
    tree_free(data, existing);
    return jui_data_ok;
}

static JuiDataStatus put_last(const Writer *writer, uint32_t container, JuiBytes segment, uint32_t fresh) {
    JuiData *data = writer->data;
    if (path_forbidden(segment) || !is_container(data, container)) {
        return jui_data_invalid;
    }
    uint32_t existing = tree_step(data, container, segment);
    if (existing == jui_data_none) {
        return attach_new(data, container, segment, fresh);
    }
    if (writer->insert) {
        JuiDataStatus status = shift_one(data, existing, false);
        return status == jui_data_ok ? attach_new(data, container, segment, fresh) : status;
    }
    if (tree_same_scalar(data, existing, fresh)) {
        tree_free(data, fresh);
        return jui_data_unchanged;
    }
    tree_replace(data, existing, fresh);
    return jui_data_ok;
}

static JuiDataStatus replace_root(JuiData *data, uint32_t surface, uint32_t fresh) {
    if (fresh == jui_data_none) {
        fresh = tree_alloc(data, jui_kind_object);
    }
    if (fresh == jui_data_none) {
        return jui_data_full;
    }
    tree_free(data, data->roots[surface]);
    data->roots[surface] = fresh;
    return jui_data_ok;
}

static bool has_segment(JuiBytes path) {
    uint32_t offset = 0;
    JuiBytes segment = {0, 0};
    return path_next(path, &offset, &segment);
}

static JuiDataStatus write_path(Writer *writer, uint32_t root, JuiBytes path, uint32_t fresh) {
    JuiBytes last = {0, 0};
    uint32_t container = descend(writer, root, path, &last);
    bool lost = container == jui_data_none;
    if (!lost && writer->erase) {
        return erase_last(writer->data, container, last, writer->insert);
    }
    JuiDataStatus missed = writer->status == jui_data_ok ? jui_data_invalid : writer->status;
    JuiDataStatus status = lost ? missed : put_last(writer, container, last, fresh);
    if (lost || status == jui_data_invalid || status == jui_data_full) {
        take_back(writer);
        tree_free(writer->data, fresh);
    }
    return status;
}

static JuiDataStatus place(Writer *writer, uint32_t surface, JuiBytes path, uint32_t fresh) {
    if (writer->status != jui_data_ok) {
        return writer->status;
    }
    if (!has_segment(path)) {
        return replace_root(writer->data, surface, fresh);
    }
    return write_path(writer, writer->data->roots[surface], path, fresh);
}

__attribute__((noinline, minsize)) JuiDataStatus jui_data_remove_at(JuiData *data, const JuiDataPlace *target) {
    JuiBytes path = {target->bytes, target->length};
    if (jui_data_root(data, target->surface) == jui_data_none) {
        return jui_data_invalid;
    }
    Writer writer = writer_on(data, true, target->list);
    return place(&writer, target->surface, path, jui_data_none);
}

JuiDataStatus jui_data_remove_raw(JuiData *data, uint32_t surface, const uint8_t *bytes, uint32_t length) {
    JuiDataPlace target = {surface, bytes, length, false};
    return jui_data_remove_at(data, &target);
}

static uint32_t scalar_node(JuiData *data, const JuiScalar *value, JuiDataStatus *status) {
    uint32_t node = value->kind == jui_kind_absent ? jui_data_none : tree_alloc(data, value->kind);
    *status = node == jui_data_none ? (value->kind == jui_kind_absent ? jui_data_invalid : jui_data_full) : jui_data_ok;
    if (node == jui_data_none) {
        return node;
    }
    data->number[node] = value->number;
    data->number[node].mantissa = value->kind == jui_kind_bool ? (value->flag ? 1 : 0) : value->number.mantissa;
    data->count[node] = value->kind == jui_kind_array ? jui_data_declared(data, node) : 0;
    if (value->kind == jui_kind_string && !tree_set_text(data, node, value->text)) {
        tree_free(data, node);
        *status = jui_data_full;
        return jui_data_none;
    }
    return node;
}

__attribute__((noinline, minsize)) JuiDataStatus jui_data_put_at(JuiData *data, const JuiDataPlace *target, const JuiScalar *value) {
    if (jui_data_root(data, target->surface) == jui_data_none) {
        return jui_data_invalid;
    }
    Writer writer = writer_on(data, false, target->list);
    uint32_t fresh = scalar_node(data, value, &writer.status);
    return place(&writer, target->surface, (JuiBytes){target->bytes, target->length}, fresh);
}

JuiDataStatus jui_data_put(JuiData *data, uint32_t surface, JuiBytes path, const JuiScalar *value) {
    JuiDataPlace target = {surface, path.bytes, path.length, false};
    return jui_data_put_at(data, &target, value);
}
