#include <string.h>

#include "jui_inspect.h"
#include "jui_tables.h"

struct json_writer {
    char *out;
    uint32_t capacity;
    uint32_t length;
    int overflow;
};

static void write_bytes(struct json_writer *writer, const char *bytes, uint32_t length)
{
    if (writer->overflow || length > writer->capacity - writer->length) {
        writer->overflow = 1;
        return;
    }
    memcpy(writer->out + writer->length, bytes, length);
    writer->length += length;
}

static void write_text(struct json_writer *writer, const char *text)
{
    write_bytes(writer, text, (uint32_t)strlen(text));
}

static void write_string(struct json_writer *writer, const char *text, uint32_t length)
{
    static const char hex[] = "0123456789abcdef";
    uint32_t index;
    write_bytes(writer, "\"", 1);
    for (index = 0; index < length; index++) {
        uint8_t byte = (uint8_t)text[index];
        if (byte == '"' || byte == '\\') {
            char escaped[2] = {'\\', (char)byte};
            write_bytes(writer, escaped, 2);
        } else if (byte < 0x20) {
            char escaped[6] = {'\\', 'u', '0', '0', hex[byte >> 4], hex[byte & 15]};
            write_bytes(writer, escaped, 6);
        } else {
            write_bytes(writer, (const char *)&byte, 1);
        }
    }
    write_bytes(writer, "\"", 1);
}

static void write_block_string(struct json_writer *writer, const struct jui_store *store, uint32_t block)
{
    uint32_t length;
    const char *text = arena_text(store, block, &length);
    write_string(writer, text, length);
}

static void write_scalar(struct json_writer *writer, const struct jui_store *store, uint16_t node)
{
    uint32_t length;
    switch (store->nodes.kind[node]) {
    case JUI_DATA_STRING:
        write_block_string(writer, store, store->nodes.value_block[node]);
        break;
    case JUI_DATA_NUMBER:
        {
            const char *text = arena_text(store, store->nodes.value_block[node], &length);
            write_bytes(writer, text, length);
        }
        break;
    case JUI_DATA_TRUE:
        write_text(writer, "true");
        break;
    case JUI_DATA_FALSE:
        write_text(writer, "false");
        break;
    default:
        write_text(writer, "null");
        break;
    }
}

static int is_data_container(const struct jui_store *store, uint16_t node)
{
    return store->nodes.kind[node] == JUI_DATA_OBJECT || store->nodes.kind[node] == JUI_DATA_ARRAY;
}

static void enter_node(struct json_writer *writer, const struct jui_store *store, uint16_t node, uint16_t root)
{
    uint16_t parent = store->nodes.parent[node];
    if (node != root && store->nodes.kind[parent] == JUI_DATA_OBJECT) {
        write_block_string(writer, store, store->nodes.key_block[node]);
        write_bytes(writer, ":", 1);
    }
    if (!is_data_container(store, node)) {
        write_scalar(writer, store, node);
        return;
    }
    write_bytes(writer, store->nodes.kind[node] == JUI_DATA_OBJECT ? "{" : "[", 1);
}

static void close_node(struct json_writer *writer, const struct jui_store *store, uint16_t node)
{
    if (is_data_container(store, node)) {
        write_bytes(writer, store->nodes.kind[node] == JUI_DATA_OBJECT ? "}" : "]", 1);
    }
}

static uint16_t leave_until_sibling(struct json_writer *writer, const struct jui_store *store, uint16_t node, uint16_t root)
{
    while (node != root) {
        if (store->nodes.next_sibling[node] != 0) {
            write_bytes(writer, ",", 1);
            return store->nodes.next_sibling[node];
        }
        node = store->nodes.parent[node];
        close_node(writer, store, node);
    }
    return 0;
}

uint32_t jui_write_data(const struct jui_store *store, uint16_t node, char *out, uint32_t capacity)
{
    struct json_writer writer = {out, capacity, 0, 0};
    uint16_t root = node;
    while (node != 0 && !writer.overflow) {
        enter_node(&writer, store, node, root);
        if (is_data_container(store, node) && store->nodes.first_child[node] != 0) {
            node = store->nodes.first_child[node];
            continue;
        }
        close_node(&writer, store, node);
        node = leave_until_sibling(&writer, store, node, root);
    }
    return writer.overflow ? JUI_WRITE_OVERFLOW : writer.length;
}

static void write_atom_member(struct json_writer *writer, const struct jui_store *store, const char *key, uint16_t atom)
{
    uint32_t length;
    const char *text;
    if (atom == 0) {
        return;
    }
    text = atom_text(store, atom, &length);
    write_bytes(writer, ",", 1);
    write_string(writer, key, (uint32_t)strlen(key));
    write_bytes(writer, ":", 1);
    write_string(writer, text, length);
}

static void write_property(struct json_writer *writer, const struct jui_store *store, uint16_t property)
{
    uint32_t length;
    const char *text = atom_text(store, store->properties.key[property], &length);
    write_bytes(writer, ",", 1);
    write_string(writer, text, length);
    write_bytes(writer, ":", 1);
    text = arena_text(store, store->properties.block[property], &length);
    write_bytes(writer, text, length);
}

static void write_component(struct json_writer *writer, const struct jui_store *store, uint16_t row)
{
    const struct jui_components *components = &store->components;
    uint32_t length;
    const char *id = atom_text(store, components->id[row], &length);
    uint16_t index;
    write_text(writer, "{\"id\":");
    write_string(writer, id, length);
    write_atom_member(writer, store, "component", components->type[row]);
    write_atom_member(writer, store, "@catalogId", components->catalog[row]);
    for (index = 0; index < components->property_count[row]; index++) {
        write_property(writer, store, (uint16_t)(components->first_property[row] + index));
    }
    write_bytes(writer, "}", 1);
}

uint32_t jui_write_component(const struct jui_store *store, uint16_t row, char *out, uint32_t capacity)
{
    struct json_writer writer = {out, capacity, 0, 0};
    write_component(&writer, store, row);
    return writer.overflow ? JUI_WRITE_OVERFLOW : writer.length;
}

static int compare_atoms(const struct jui_store *store, uint16_t left, uint16_t right)
{
    uint32_t left_length;
    uint32_t right_length;
    const char *left_text = atom_text(store, left, &left_length);
    const char *right_text = atom_text(store, right, &right_length);
    uint32_t shorter = left_length < right_length ? left_length : right_length;
    int order = memcmp(left_text, right_text, shorter);
    if (order != 0) {
        return order;
    }
    return left_length < right_length ? -1 : left_length > right_length ? 1 : 0;
}

static int is_surface_row(const struct jui_store *store, uint16_t row, uint8_t surface)
{
    return (store->components.flags[row] & JUI_COMPONENT_LIVE) && store->components.surface[row] == surface;
}

static uint16_t next_row_by_id(const struct jui_store *store, uint8_t surface, uint16_t previous)
{
    uint16_t best = 0;
    uint16_t row;
    for (row = 1; row < store->components.high_water; row++) {
        uint16_t id = store->components.id[row];
        if (!is_surface_row(store, row, surface)) {
            continue;
        }
        if (previous != 0 && compare_atoms(store, id, store->components.id[previous]) <= 0) {
            continue;
        }
        if (best == 0 || compare_atoms(store, id, store->components.id[best]) < 0) {
            best = row;
        }
    }
    return best;
}

uint32_t jui_write_surface_components(const struct jui_store *store, uint8_t surface, char *out, uint32_t capacity)
{
    struct json_writer writer = {out, capacity, 0, 0};
    uint16_t row = next_row_by_id(store, surface, 0);
    write_bytes(&writer, "[", 1);
    while (row != 0) {
        if (writer.length > 1) {
            write_bytes(&writer, ",", 1);
        }
        write_component(&writer, store, row);
        row = next_row_by_id(store, surface, row);
    }
    write_bytes(&writer, "]", 1);
    return writer.overflow ? JUI_WRITE_OVERFLOW : writer.length;
}

static uint32_t check_block(const struct jui_store *store, uint32_t block)
{
    uint32_t length;
    uint32_t used = arena_used(store, JUI_ARENA_VALUES);
    if (block == JUI_NO_BLOCK || block < JUI_BLOCK_HEADER_BYTES || block > used) {
        return 1;
    }
    arena_text(store, block, &length);
    return length > used - block;
}

static uint32_t check_atom_block(const struct jui_store *store, uint16_t atom)
{
    uint32_t length;
    uint32_t block = store->atoms.block[atom];
    uint32_t used = arena_used(store, JUI_ARENA_ATOMS);
    if (block < JUI_BLOCK_HEADER_BYTES || block > used) {
        return 1;
    }
    atom_text(store, atom, &length);
    return length > used - block;
}

static uint32_t check_atoms(const struct jui_store *store)
{
    uint16_t atom;
    uint16_t live = 0;
    for (atom = 1; atom < store->atoms.high_water; atom++) {
        uint32_t length;
        const char *text;
        if (store->atoms.references[atom] == 0) {
            continue;
        }
        live++;
        if (check_atom_block(store, atom)) {
            return 10;
        }
        text = atom_text(store, atom, &length);
        if (atom_find(store, text, length) != atom) {
            return 11;
        }
    }
    return live == store->atoms.live ? 0 : 12;
}

static uint32_t check_row(const struct jui_store *store, uint16_t row)
{
    const struct jui_components *components = &store->components;
    uint16_t index;
    if (components->flags[row] != JUI_COMPONENT_LIVE) {
        return 20;
    }
    if (store->atoms.references[components->id[row]] == 0 || store->atoms.references[components->type[row]] == 0) {
        return 21;
    }
    if (component_find(store, components->surface[row], components->id[row]) != row) {
        return 22;
    }
    if (!(store->surfaces.flags[components->surface[row]] & JUI_SURFACE_ACTIVE)) {
        return 23;
    }
    for (index = 0; index < components->property_count[row]; index++) {
        uint16_t property = (uint16_t)(components->first_property[row] + index);
        if (property >= store->properties.used || store->properties.owner[property] != row ||
            check_block(store, store->properties.block[property])) {
            return 24;
        }
    }
    for (index = 0; index < components->edge_count[row]; index++) {
        uint16_t edge = (uint16_t)(components->first_edge[row] + index);
        if (edge >= store->edges.used || store->edges.owner[edge] != row ||
            store->atoms.references[store->edges.target[edge]] == 0) {
            return 25;
        }
    }
    return 0;
}

static uint32_t check_components(const struct jui_store *store)
{
    uint16_t row;
    uint16_t live = 0;
    for (row = 1; row < store->components.high_water; row++) {
        uint32_t code;
        if (store->components.flags[row] == 0) {
            continue;
        }
        live++;
        code = check_row(store, row);
        if (code != 0) {
            return code;
        }
    }
    return live == store->components.live ? 0 : 26;
}

static uint32_t check_node(const struct jui_store *store, uint16_t node)
{
    uint16_t child = store->nodes.first_child[node];
    uint16_t count = 0;
    uint16_t last = 0;
    if (store->nodes.kind[node] == JUI_DATA_FREE) {
        return 30;
    }
    if ((store->nodes.kind[node] == JUI_DATA_STRING || store->nodes.kind[node] == JUI_DATA_NUMBER) &&
        check_block(store, store->nodes.value_block[node])) {
        return 31;
    }
    while (child != 0) {
        if (store->nodes.parent[child] != node) {
            return 32;
        }
        if (store->nodes.kind[node] == JUI_DATA_OBJECT && check_block(store, store->nodes.key_block[child])) {
            return 33;
        }
        last = child;
        count++;
        child = store->nodes.next_sibling[child];
    }
    return count == store->nodes.child_count[node] && last == store->nodes.last_child[node] ? 0 : 34;
}

static uint32_t check_tree(const struct jui_store *store, uint16_t root, uint32_t *visited)
{
    uint16_t node = root;
    while (node != 0) {
        uint32_t code = check_node(store, node);
        if (code != 0) {
            return code;
        }
        (*visited)++;
        if (*visited > JUI_DATA_NODE_CAP) {
            return 35;
        }
        if (store->nodes.first_child[node] != 0) {
            node = store->nodes.first_child[node];
            continue;
        }
        while (node != root && store->nodes.next_sibling[node] == 0) {
            node = store->nodes.parent[node];
        }
        node = node == root ? 0 : store->nodes.next_sibling[node];
    }
    return 0;
}

static uint32_t check_surfaces(const struct jui_store *store)
{
    uint8_t surface;
    uint32_t visited = 0;
    for (surface = 1; surface <= JUI_SURFACE_CAP; surface++) {
        uint32_t code;
        if (!(store->surfaces.flags[surface] & JUI_SURFACE_ACTIVE)) {
            continue;
        }
        if (store->atoms.references[store->surfaces.id[surface]] == 0 || store->surfaces.data_root[surface] == 0) {
            return 40;
        }
        code = check_tree(store, store->surfaces.data_root[surface], &visited);
        if (code != 0) {
            return code;
        }
    }
    return visited == store->nodes.live ? 0 : 41;
}

uint32_t jui_check_store(const struct jui_store *store)
{
    uint32_t code;
    uint8_t arena;
    for (arena = 0; arena < JUI_ARENA_COUNT; arena++) {
        const struct jui_arena *state = &store->arenas[arena];
        if (state->mark != state->used || state->open_block != JUI_NO_BLOCK) {
            return 1;
        }
    }
    if (store->properties.mark != store->properties.used || store->edges.mark != store->edges.used) {
        return 2;
    }
    code = check_atoms(store);
    if (code == 0) {
        code = check_components(store);
    }
    if (code == 0) {
        code = check_surfaces(store);
    }
    return code;
}
