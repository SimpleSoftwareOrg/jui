#include "jui_data.h"

#include <string.h>

enum index_parse {
    INDEX_VALID,
    INDEX_INVALID,
    INDEX_TOO_LARGE
};

uint16_t node_allocate(struct jui_store *store, uint8_t kind)
{
    struct jui_data_nodes *nodes = &store->nodes;
    uint16_t node = nodes->free_head;
    if (node != 0) {
        nodes->free_head = nodes->next_sibling[node];
    } else if (nodes->high_water <= JUI_DATA_NODE_CAP) {
        node = nodes->high_water++;
    } else {
        return 0;
    }
    nodes->kind[node] = kind;
    nodes->parent[node] = 0;
    nodes->first_child[node] = 0;
    nodes->last_child[node] = 0;
    nodes->next_sibling[node] = 0;
    nodes->child_count[node] = 0;
    nodes->key_block[node] = JUI_NO_BLOCK;
    nodes->value_block[node] = JUI_NO_BLOCK;
    nodes->live++;
    if (nodes->live > nodes->peak_live) {
        nodes->peak_live = nodes->live;
    }
    return node;
}

uint16_t node_free_count(const struct jui_store *store)
{
    return (uint16_t)(JUI_DATA_NODE_CAP - store->nodes.live);
}

static void node_free(struct jui_store *store, uint16_t node)
{
    struct jui_data_nodes *nodes = &store->nodes;
    nodes->kind[node] = JUI_DATA_FREE;
    nodes->next_sibling[node] = nodes->free_head;
    nodes->free_head = node;
    nodes->live--;
}

void node_append_child(struct jui_store *store, uint16_t parent, uint16_t child)
{
    struct jui_data_nodes *nodes = &store->nodes;
    nodes->parent[child] = parent;
    nodes->next_sibling[child] = 0;
    if (nodes->last_child[parent] == 0) {
        nodes->first_child[parent] = child;
    } else {
        nodes->next_sibling[nodes->last_child[parent]] = child;
    }
    nodes->last_child[parent] = child;
    nodes->child_count[parent]++;
}

static uint16_t previous_sibling(const struct jui_store *store, uint16_t child)
{
    uint16_t cursor = store->nodes.first_child[store->nodes.parent[child]];
    uint16_t previous = 0;
    while (cursor != 0 && cursor != child) {
        previous = cursor;
        cursor = store->nodes.next_sibling[cursor];
    }
    return previous;
}

void node_unlink(struct jui_store *store, uint16_t child)
{
    struct jui_data_nodes *nodes = &store->nodes;
    uint16_t parent = nodes->parent[child];
    uint16_t previous;
    if (parent == 0) {
        return;
    }
    previous = previous_sibling(store, child);
    if (previous == 0) {
        nodes->first_child[parent] = nodes->next_sibling[child];
    } else {
        nodes->next_sibling[previous] = nodes->next_sibling[child];
    }
    if (nodes->last_child[parent] == child) {
        nodes->last_child[parent] = previous;
    }
    nodes->child_count[parent]--;
    nodes->parent[child] = 0;
    nodes->next_sibling[child] = 0;
}

void node_free_tree(struct jui_store *store, uint16_t root)
{
    struct jui_data_nodes *nodes = &store->nodes;
    uint16_t cursor = root;
    if (root == 0) {
        return;
    }
    node_unlink(store, root);
    while (cursor != 0) {
        if (nodes->first_child[cursor] != 0) {
            cursor = nodes->first_child[cursor];
            continue;
        }
        {
            uint16_t parent = nodes->parent[cursor];
            if (parent != 0) {
                nodes->first_child[parent] = nodes->next_sibling[cursor];
            }
            node_free(store, cursor);
            cursor = cursor == root ? 0 : parent;
        }
    }
}

static void node_replace(struct jui_store *store, uint16_t old_node, uint16_t new_node)
{
    struct jui_data_nodes *nodes = &store->nodes;
    uint16_t parent = nodes->parent[old_node];
    uint16_t previous = previous_sibling(store, old_node);
    nodes->parent[new_node] = parent;
    nodes->next_sibling[new_node] = nodes->next_sibling[old_node];
    if (previous == 0) {
        nodes->first_child[parent] = new_node;
    } else {
        nodes->next_sibling[previous] = new_node;
    }
    if (nodes->last_child[parent] == old_node) {
        nodes->last_child[parent] = new_node;
    }
    if (nodes->key_block[old_node] != JUI_NO_BLOCK) {
        nodes->key_block[new_node] = nodes->key_block[old_node];
        arena_set_owner(store, nodes->key_block[new_node], new_node);
        nodes->key_block[old_node] = JUI_NO_BLOCK;
    }
    nodes->parent[old_node] = 0;
    nodes->next_sibling[old_node] = 0;
    node_free_tree(store, old_node);
}

uint16_t node_find_member(const struct jui_store *store, uint16_t object, const char *key, uint32_t length)
{
    uint16_t cursor = store->nodes.first_child[object];
    while (cursor != 0) {
        uint32_t stored_length;
        const char *stored = arena_text(store, store->nodes.key_block[cursor], &stored_length);
        if (stored_length == length && memcmp(stored, key, length) == 0) {
            return cursor;
        }
        cursor = store->nodes.next_sibling[cursor];
    }
    return 0;
}

static uint16_t node_child_at(const struct jui_store *store, uint16_t array, uint32_t index)
{
    uint16_t cursor = store->nodes.first_child[array];
    while (cursor != 0 && index > 0) {
        cursor = store->nodes.next_sibling[cursor];
        index--;
    }
    return cursor;
}

static enum jui_code data_error(struct jui_store *store, const char *detail)
{
    store->detail = detail;
    return JUI_DATA_ERROR;
}

static int segment_is(const struct jui_path *path, uint16_t segment, const char *text)
{
    uint32_t length = (uint32_t)strlen(text);
    return path->length[segment] == length && memcmp(path->text + path->start[segment], text, length) == 0;
}

static int segment_is_forbidden(const struct jui_path *path, uint16_t segment)
{
    return segment_is(path, segment, "__proto__") || segment_is(path, segment, "constructor") ||
           segment_is(path, segment, "prototype");
}

static enum jui_code decode_segment_byte(struct jui_store *store, const char *source, uint32_t length, uint32_t *index)
{
    struct jui_path *path = &store->path;
    char decoded = source[*index];
    uint16_t used = (uint16_t)(path->start[path->count] + path->length[path->count]);
    if (decoded == '~') {
        if (*index + 1 >= length || (source[*index + 1] != '0' && source[*index + 1] != '1')) {
            return data_error(store, "Invalid JSON Pointer escape");
        }
        decoded = source[*index + 1] == '0' ? '~' : '/';
        (*index)++;
    }
    if (used >= JUI_DATA_PATH_CAP) {
        return data_error(store, "Path exceeds the path cap");
    }
    path->text[used] = decoded;
    path->length[path->count]++;
    (*index)++;
    return JUI_OK;
}

static enum jui_code finish_segment(struct jui_store *store)
{
    struct jui_path *path = &store->path;
    if (path->length[path->count] == 0) {
        return JUI_OK;
    }
    if (segment_is_forbidden(path, path->count)) {
        return data_error(store, "Forbidden path segment");
    }
    path->count++;
    return JUI_OK;
}

static enum jui_code begin_segment(struct jui_store *store)
{
    struct jui_path *path = &store->path;
    uint16_t used = 0;
    if (path->count > 0) {
        used = (uint16_t)(path->start[path->count - 1] + path->length[path->count - 1]);
    }
    if (path->count >= JUI_JSON_DEPTH_CAP) {
        return data_error(store, "Path has too many segments");
    }
    path->start[path->count] = used;
    path->length[path->count] = 0;
    return JUI_OK;
}

static enum jui_code parse_path(struct jui_store *store, const char *source, uint32_t length)
{
    uint32_t index = 0;
    enum jui_code code;
    store->path.count = 0;
    code = begin_segment(store);
    while (code == JUI_OK && index < length) {
        if (source[index] == '/') {
            index++;
            code = finish_segment(store);
            if (code == JUI_OK) {
                code = begin_segment(store);
            }
        } else {
            code = decode_segment_byte(store, source, length, &index);
        }
    }
    if (code != JUI_OK) {
        return code;
    }
    return finish_segment(store);
}

static int segment_looks_numeric(const struct jui_path *path, uint16_t segment)
{
    uint16_t index;
    if (path->length[segment] == 0) {
        return 0;
    }
    for (index = 0; index < path->length[segment]; index++) {
        char digit = path->text[path->start[segment] + index];
        if (digit < '0' || digit > '9') {
            return 0;
        }
    }
    return 1;
}

static enum index_parse parse_index(const struct jui_path *path, uint16_t segment, uint32_t *value)
{
    const char *text = path->text + path->start[segment];
    uint16_t length = path->length[segment];
    uint16_t index;
    *value = 0;
    if (!segment_looks_numeric(path, segment) || (length > 1 && text[0] == '0')) {
        return INDEX_INVALID;
    }
    if (length > 9) {
        return INDEX_TOO_LARGE;
    }
    for (index = 0; index < length; index++) {
        *value = *value * 10 + (uint32_t)(text[index] - '0');
    }
    return *value > JUI_LIST_INDEX_CAP ? INDEX_TOO_LARGE : INDEX_VALID;
}

static uint16_t lookup_child(const struct jui_store *store, uint16_t node, uint16_t segment)
{
    const struct jui_path *path = &store->path;
    uint32_t index;
    if (store->nodes.kind[node] == JUI_DATA_OBJECT) {
        return node_find_member(store, node, path->text + path->start[segment], path->length[segment]);
    }
    if (store->nodes.kind[node] == JUI_DATA_ARRAY && parse_index(path, segment, &index) == INDEX_VALID) {
        return node_child_at(store, node, index);
    }
    return 0;
}

enum jui_code data_get(struct jui_store *store, uint16_t root, const char *path, uint32_t length, uint16_t *node)
{
    enum jui_code code = parse_path(store, path, length);
    uint16_t segment;
    uint16_t cursor = root;
    *node = 0;
    if (code != JUI_OK) {
        return code;
    }
    for (segment = 0; segment < store->path.count && cursor != 0; segment++) {
        cursor = lookup_child(store, cursor, segment);
    }
    *node = cursor;
    return JUI_OK;
}

static enum jui_code array_index(struct jui_store *store, uint16_t segment, uint32_t *index)
{
    enum index_parse parsed = parse_index(&store->path, segment, index);
    if (parsed == INDEX_INVALID) {
        return data_error(store, "List path has a non-numeric segment");
    }
    if (parsed == INDEX_TOO_LARGE) {
        return data_error(store, "List index exceeds the list index cap");
    }
    return JUI_OK;
}

static enum jui_code step_existing(struct jui_store *store, uint16_t cursor, uint16_t segment, uint16_t *child)
{
    uint32_t index;
    uint8_t kind = store->nodes.kind[cursor];
    *child = 0;
    if (kind == JUI_DATA_OBJECT) {
        *child = lookup_child(store, cursor, segment);
        return JUI_OK;
    }
    if (kind == JUI_DATA_ARRAY) {
        enum jui_code code = array_index(store, segment, &index);
        if (code == JUI_OK) {
            *child = node_child_at(store, cursor, index);
        }
        return code;
    }
    return data_error(store, "Cannot set path through a primitive value");
}

static enum jui_code delete_at(struct jui_store *store, uint16_t cursor, uint16_t segment)
{
    uint16_t child;
    uint16_t null_node;
    enum jui_code code = step_existing(store, cursor, segment, &child);
    if (code != JUI_OK || child == 0) {
        return code;
    }
    if (store->nodes.kind[cursor] == JUI_DATA_OBJECT) {
        node_free_tree(store, child);
        return JUI_OK;
    }
    null_node = node_allocate(store, JUI_DATA_NULL);
    if (null_node == 0) {
        return data_error(store, "Data model node cap reached");
    }
    node_replace(store, child, null_node);
    return JUI_OK;
}

static uint32_t padding_for(struct jui_store *store, uint16_t parent, uint32_t index)
{
    uint32_t existing = parent == 0 ? 0 : store->nodes.child_count[parent];
    return index > existing ? index - existing : 0;
}

struct set_plan {
    uint32_t nodes;
    uint32_t bytes;
};

static enum jui_code plan_step(struct jui_store *store, uint16_t parent, uint8_t parent_kind, uint16_t segment,
                               struct set_plan *plan)
{
    uint32_t index;
    if (parent_kind == JUI_DATA_ARRAY) {
        enum jui_code code = array_index(store, segment, &index);
        if (code != JUI_OK) {
            return code;
        }
        plan->nodes += padding_for(store, parent, index);
        return JUI_OK;
    }
    if (parent_kind == JUI_DATA_OBJECT) {
        if (parent == 0 || lookup_child(store, parent, segment) == 0) {
            plan->bytes += JUI_BLOCK_HEADER_BYTES + store->path.length[segment];
        }
        return JUI_OK;
    }
    return data_error(store, "Cannot set path through a primitive value");
}

static uint8_t container_kind_for(const struct jui_store *store, uint16_t segment)
{
    return segment_looks_numeric(&store->path, segment) ? JUI_DATA_ARRAY : JUI_DATA_OBJECT;
}

static enum jui_code plan_creation(struct jui_store *store, uint16_t cursor, uint16_t first, struct set_plan *plan)
{
    uint16_t segment;
    uint16_t parent = cursor;
    uint8_t parent_kind = store->nodes.kind[cursor];
    for (segment = first; segment < store->path.count; segment++) {
        enum jui_code code = plan_step(store, parent, parent_kind, segment, plan);
        if (code != JUI_OK) {
            return code;
        }
        if (segment + 1 < store->path.count) {
            plan->nodes++;
            parent_kind = container_kind_for(store, (uint16_t)(segment + 1));
            parent = 0;
        }
    }
    if (plan->nodes > node_free_count(store)) {
        return data_error(store, "Data model node cap reached");
    }
    if (plan->bytes > arena_free_bytes(store)) {
        return data_error(store, "Data model arena cap reached");
    }
    return JUI_OK;
}

static void attach_member(struct jui_store *store, uint16_t object, uint16_t segment, uint16_t node)
{
    const struct jui_path *path = &store->path;
    uint16_t existing = lookup_child(store, object, segment);
    if (existing != 0) {
        node_replace(store, existing, node);
        return;
    }
    store->nodes.key_block[node] =
        arena_allocate(store, path->text + path->start[segment], path->length[segment], JUI_OWNER_DATA_KEY, node);
    node_append_child(store, object, node);
}

static void attach_element(struct jui_store *store, uint16_t array, uint16_t segment, uint16_t node)
{
    uint32_t index = 0;
    uint16_t existing;
    parse_index(&store->path, segment, &index);
    existing = node_child_at(store, array, index);
    if (existing != 0) {
        node_replace(store, existing, node);
        return;
    }
    while (store->nodes.child_count[array] < index) {
        node_append_child(store, array, node_allocate(store, JUI_DATA_NULL));
    }
    node_append_child(store, array, node);
}

static void attach(struct jui_store *store, uint16_t parent, uint16_t segment, uint16_t node)
{
    if (store->nodes.kind[parent] == JUI_DATA_ARRAY) {
        attach_element(store, parent, segment, node);
    } else {
        attach_member(store, parent, segment, node);
    }
}

static enum jui_code create_path(struct jui_store *store, uint16_t cursor, uint16_t first, uint16_t value)
{
    struct set_plan plan = {0, 0};
    uint16_t segment;
    enum jui_code code = plan_creation(store, cursor, first, &plan);
    if (code != JUI_OK) {
        return code;
    }
    for (segment = first; segment + 1 < store->path.count; segment++) {
        uint16_t container = node_allocate(store, container_kind_for(store, (uint16_t)(segment + 1)));
        attach(store, cursor, segment, container);
        cursor = container;
    }
    attach(store, cursor, (uint16_t)(store->path.count - 1), value);
    return JUI_OK;
}

static enum jui_code replace_root(struct jui_store *store, uint16_t *root, uint16_t value)
{
    if (value == 0) {
        value = node_allocate(store, JUI_DATA_OBJECT);
        if (value == 0) {
            return data_error(store, "Data model node cap reached");
        }
    }
    node_free_tree(store, *root);
    *root = value;
    return JUI_OK;
}

static enum jui_code walk_existing(struct jui_store *store, uint16_t *cursor, uint16_t *segment)
{
    while (*segment + 1 < store->path.count) {
        uint16_t child;
        enum jui_code code = step_existing(store, *cursor, *segment, &child);
        if (code != JUI_OK) {
            return code;
        }
        if (child == 0 || store->nodes.kind[child] == JUI_DATA_NULL) {
            return JUI_OK;
        }
        *cursor = child;
        (*segment)++;
    }
    return JUI_OK;
}

enum jui_code data_set(struct jui_store *store, uint16_t *root, const char *path, uint32_t length, uint16_t value)
{
    uint16_t cursor = *root;
    uint16_t segment = 0;
    enum jui_code code = parse_path(store, path, length);
    if (code != JUI_OK) {
        return code;
    }
    if (store->path.count == 0) {
        return replace_root(store, root, value);
    }
    code = walk_existing(store, &cursor, &segment);
    if (code != JUI_OK) {
        return code;
    }
    if (value == 0) {
        if (segment + 1 < store->path.count) {
            return JUI_OK;
        }
        return delete_at(store, cursor, segment);
    }
    return create_path(store, cursor, segment, value);
}
