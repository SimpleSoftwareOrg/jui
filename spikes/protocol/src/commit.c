#include <stdio.h>
#include <string.h>

#include "builder_internal.h"
#include "jui_data.h"
#include "jui_tables.h"

static void component_path(char *out, uint32_t index, const char *field)
{
    snprintf(out, JUI_KEY_PATH_CAP + 1, "/components/%u/%s", (unsigned)index, field);
}

static const struct jui_catalog *find_catalog(const struct jui_store *store, uint16_t atom)
{
    uint8_t index;
    for (index = 0; index < store->catalog_count; index++) {
        if (atom_equals(store, atom, store->catalogs[index]->catalog_id)) {
            return store->catalogs[index];
        }
    }
    return NULL;
}

static int find_catalog_component(const struct jui_store *store, const struct jui_catalog *catalog, uint16_t type)
{
    uint16_t index;
    for (index = 0; index < catalog->component_count; index++) {
        if (atom_equals(store, type, catalog->component_names[index])) {
            return index;
        }
    }
    return -1;
}

static int has_property(const struct jui_store *store, uint16_t row, const char *name)
{
    uint16_t atom = atom_find(store, name, (uint32_t)strlen(name));
    return atom != 0 && component_find_property(store, row, atom) != 0;
}

static enum jui_code check_required(struct jui_protocol *protocol, uint16_t row, uint32_t index,
                                    const char *const *required)
{
    char path[JUI_KEY_PATH_CAP + 1];
    for (; required != NULL && *required != NULL; required++) {
        if (strcmp(*required, "id") == 0 || strcmp(*required, "component") == 0) {
            continue;
        }
        if (!has_property(&protocol->store, row, *required)) {
            snprintf(path, sizeof path, "/components/%u", (unsigned)index);
            return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Component is missing a required property", path);
        }
    }
    return JUI_OK;
}

static enum jui_code check_catalog(struct jui_protocol *protocol, uint16_t row, uint32_t index, uint16_t surface_catalog)
{
    struct jui_store *store = &protocol->store;
    uint16_t catalog_atom = store->components.catalog[row] != 0 ? store->components.catalog[row] : surface_catalog;
    const struct jui_catalog *catalog;
    char path[JUI_KEY_PATH_CAP + 1];
    int entry;
    if (store->catalog_count == 0) {
        return JUI_OK;
    }
    component_path(path, index, "component");
    if (catalog_atom == 0) {
        return builder_fail_at(protocol, JUI_CATALOG_NOT_FOUND, "Surface has no default catalogId", path);
    }
    catalog = find_catalog(store, catalog_atom);
    if (catalog == NULL) {
        return builder_fail_at(protocol, JUI_CATALOG_NOT_FOUND, "Catalog not found", path);
    }
    entry = find_catalog_component(store, catalog, store->components.type[row]);
    if (entry < 0) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Unknown component type for the catalog", path);
    }
    return check_required(protocol, row, index, catalog->required_properties[entry]);
}

static enum jui_code check_component(struct jui_protocol *protocol, uint16_t row, uint32_t index, uint16_t surface_catalog)
{
    struct jui_store *store = &protocol->store;
    uint16_t id = store->components.id[row];
    char path[JUI_KEY_PATH_CAP + 1];
    if (id == 0) {
        component_path(path, index, "id");
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Component is missing id", path);
    }
    component_path(path, index, "component");
    if (store->components.type[row] == 0) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Component is missing component", path);
    }
    if (atom_equals(store, store->components.type[row], "Surface")) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Surface cannot be sent as a component", path);
    }
    if (store->atoms.stamp[id] == store->transaction) {
        component_path(path, index, "id");
        return builder_fail_at(protocol, JUI_INTEGRITY_ERROR, "Duplicate component id in one message", path);
    }
    store->atoms.stamp[id] = store->transaction;
    return check_catalog(protocol, row, index, surface_catalog);
}

static void edge_path(const struct jui_store *store, char *out, uint32_t index, uint16_t edge, uint16_t position)
{
    switch (store->edges.role[edge]) {
    case JUI_EDGE_CHILD:
        component_path(out, index, "child");
        break;
    case JUI_EDGE_CHILDREN:
        snprintf(out, JUI_KEY_PATH_CAP + 1, "/components/%u/children/%u", (unsigned)index, (unsigned)position);
        break;
    default:
        component_path(out, index, "children/componentId");
        break;
    }
}

static enum jui_code check_references(struct jui_protocol *protocol, uint16_t row, uint32_t index)
{
    struct jui_store *store = &protocol->store;
    char path[JUI_KEY_PATH_CAP + 1];
    uint16_t position = 0;
    uint16_t offset;
    for (offset = 0; offset < store->components.edge_count[row]; offset++) {
        uint16_t edge = (uint16_t)(store->components.first_edge[row] + offset);
        uint32_t length;
        const char *text = atom_text(store, store->edges.target[edge], &length);
        if (!builder_is_identifier(text, length)) {
            edge_path(store, path, index, edge, position);
            return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Child reference must be a UAX #31 identifier", path);
        }
        position = (uint16_t)(position + (store->edges.role[edge] == JUI_EDGE_CHILDREN));
    }
    return JUI_OK;
}

static enum jui_code validate_components(struct jui_protocol *protocol, uint16_t surface_catalog)
{
    uint16_t row = protocol->builder.staged_head;
    uint32_t index = 0;
    while (row != 0) {
        enum jui_code code = check_component(protocol, row, index, surface_catalog);
        if (code != JUI_OK) {
            return code;
        }
        row = protocol->store.components.next[row];
        index++;
    }
    row = protocol->builder.staged_head;
    for (index = 0; row != 0 && protocol->store.strict; index++) {
        enum jui_code code = check_references(protocol, row, index);
        if (code != JUI_OK) {
            return code;
        }
        row = protocol->store.components.next[row];
    }
    return JUI_OK;
}

static void apply_components(struct jui_protocol *protocol, uint8_t surface)
{
    struct jui_store *store = &protocol->store;
    uint16_t row = protocol->builder.staged_head;
    while (row != 0) {
        uint16_t next = store->components.next[row];
        uint16_t old = component_find(store, surface, store->components.id[row]);
        if (old != 0) {
            component_index_remove(store, old);
            component_release(store, old);
        }
        store->components.surface[row] = surface;
        component_index_insert(store, row);
        row = next;
    }
    protocol->builder.staged_head = 0;
    protocol->builder.staged_tail = 0;
}

static enum jui_code require_surface_id(struct jui_protocol *protocol)
{
    if (protocol->builder.surface_atom == 0) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "surfaceId is required", "/surfaceId");
    }
    return JUI_OK;
}

static enum jui_code find_active_surface(struct jui_protocol *protocol, uint8_t *surface)
{
    enum jui_code code = require_surface_id(protocol);
    if (code != JUI_OK) {
        return code;
    }
    *surface = surface_find(&protocol->store, protocol->builder.surface_atom);
    if (*surface == 0) {
        return builder_fail_at(protocol, JUI_INTEGRITY_ERROR, "Surface is not active", "/surfaceId");
    }
    return JUI_OK;
}

static enum jui_code check_create(struct jui_protocol *protocol, uint8_t *surface)
{
    struct jui_store *store = &protocol->store;
    enum jui_code code = require_surface_id(protocol);
    if (code != JUI_OK) {
        return code;
    }
    if (surface_find(store, protocol->builder.surface_atom) != 0) {
        return builder_fail_at(protocol, JUI_INTEGRITY_ERROR, "Surface is already active", "/surfaceId");
    }
    *surface = surface_allocate(store);
    if (*surface == 0) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Surface cap reached", "/surfaceId");
    }
    if (protocol->builder.data_root == 0 && node_free_count(store) == 0) {
        return builder_fail_at(protocol, JUI_DATA_ERROR, "Data model node cap reached", "/dataModel");
    }
    return validate_components(protocol, protocol->builder.catalog_atom);
}

static enum jui_code commit_create(struct jui_protocol *protocol)
{
    struct jui_store *store = &protocol->store;
    struct jui_builder *builder = &protocol->builder;
    uint8_t surface = 0;
    enum jui_code code = check_create(protocol, &surface);
    if (code != JUI_OK) {
        return code;
    }
    store->surfaces.id[surface] = builder->surface_atom;
    store->surfaces.catalog[surface] = builder->catalog_atom;
    store->surfaces.flags[surface] = (uint8_t)(JUI_SURFACE_ACTIVE | (builder->send_data_model ? JUI_SURFACE_SEND_DATA_MODEL : 0));
    atom_retain(store, builder->surface_atom);
    builder->catalog_atom = 0;
    store->surfaces.data_root[surface] =
        builder->data_root != 0 ? builder->data_root : node_allocate(store, JUI_DATA_OBJECT);
    builder->data_root = 0;
    apply_components(protocol, surface);
    return JUI_OK;
}

static enum jui_code commit_update_components(struct jui_protocol *protocol)
{
    uint8_t surface = 0;
    enum jui_code code = find_active_surface(protocol, &surface);
    if (code == JUI_OK) {
        code = validate_components(protocol, protocol->store.surfaces.catalog[surface]);
    }
    if (code == JUI_OK) {
        apply_components(protocol, surface);
    }
    return code;
}

static enum jui_code commit_update_data(struct jui_protocol *protocol)
{
    struct jui_store *store = &protocol->store;
    struct jui_builder *builder = &protocol->builder;
    uint8_t surface = 0;
    uint16_t value = builder->data_root;
    enum jui_code code = find_active_surface(protocol, &surface);
    if (code != JUI_OK) {
        return code;
    }
    if (!builder->has_value) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "value is required", "/value");
    }
    if (value != 0 && store->nodes.kind[value] == JUI_DATA_NULL) {
        node_free_tree(store, value);
        builder->data_root = 0;
        value = 0;
    }
    code = data_set(store, &store->surfaces.data_root[surface], builder->has_path ? builder->data_path : "/",
                    builder->has_path ? builder->data_path_length : 1, value);
    if (code != JUI_OK) {
        return builder_fail_at(protocol, code, store->detail, "/path");
    }
    builder->data_root = 0;
    return JUI_OK;
}

void builder_destroy_surface(struct jui_store *store, uint8_t surface)
{
    uint16_t row;
    for (row = 1; row < store->components.high_water; row++) {
        if ((store->components.flags[row] & JUI_COMPONENT_LIVE) && store->components.surface[row] == surface) {
            component_index_remove(store, row);
            component_release(store, row);
        }
    }
    node_free_tree(store, store->surfaces.data_root[surface]);
    atom_release(store, store->surfaces.id[surface]);
    atom_release(store, store->surfaces.catalog[surface]);
    store->surfaces.id[surface] = 0;
    store->surfaces.catalog[surface] = 0;
    store->surfaces.data_root[surface] = 0;
    store->surfaces.flags[surface] = 0;
}

static enum jui_code commit_delete(struct jui_protocol *protocol)
{
    enum jui_code code = require_surface_id(protocol);
    uint8_t surface;
    if (code != JUI_OK) {
        return code;
    }
    surface = surface_find(&protocol->store, protocol->builder.surface_atom);
    if (surface != 0) {
        builder_destroy_surface(&protocol->store, surface);
    }
    return JUI_OK;
}

enum jui_code builder_commit(struct jui_protocol *protocol)
{
    struct jui_builder *builder = &protocol->builder;
    if (!builder->has_version) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Missing required version field", "");
    }
    if (!builder->version_ok) {
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Unsupported protocol version", "");
    }
    switch (builder->kind) {
    case JUI_MESSAGE_CREATE_SURFACE:
        return commit_create(protocol);
    case JUI_MESSAGE_UPDATE_COMPONENTS:
        return commit_update_components(protocol);
    case JUI_MESSAGE_UPDATE_DATA_MODEL:
        return commit_update_data(protocol);
    case JUI_MESSAGE_DELETE_SURFACE:
        return commit_delete(protocol);
    case JUI_MESSAGE_NONE:
        return builder_fail_at(protocol, JUI_VALIDATION_FAILED, "Message has no message kind", "");
    default:
        return JUI_OK;
    }
}

static void release_builder_atoms(struct jui_protocol *protocol)
{
    struct jui_builder *builder = &protocol->builder;
    atom_release(&protocol->store, builder->pending_key_atom);
    atom_release(&protocol->store, builder->surface_atom);
    atom_release(&protocol->store, builder->catalog_atom);
    builder->pending_key_atom = 0;
    builder->surface_atom = 0;
    builder->catalog_atom = 0;
}

void builder_rollback(struct jui_protocol *protocol)
{
    struct jui_store *store = &protocol->store;
    struct jui_builder *builder = &protocol->builder;
    uint16_t row = builder->staged_head;
    while (row != 0) {
        uint16_t next = store->components.next[row];
        component_release(store, row);
        row = next;
    }
    builder->staged_head = 0;
    builder->staged_tail = 0;
    release_builder_atoms(protocol);
    node_free_tree(store, builder->data_root);
    builder->data_root = 0;
    properties_rollback(store);
    edges_rollback(store);
    arena_rollback(store);
}

void builder_report_success(struct jui_protocol *protocol)
{
    struct jui_store *store = &protocol->store;
    struct jui_builder *builder = &protocol->builder;
    builder_fail_at(protocol, JUI_OK, NULL, "");
    builder->failure_prepared = 0;
    release_builder_atoms(protocol);
    arena_commit(store);
    properties_commit(store);
    edges_commit(store);
    if (protocol->on_result != NULL) {
        protocol->on_result(protocol->context, &builder->result);
    }
    builder_reset(builder);
}
