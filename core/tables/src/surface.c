#include <string.h>

#include "block.h"

static const char basic_catalog_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

static bool equal_text(JuiBytes bytes, const char *text, uint32_t length) {
    return bytes.length == length && memcmp(bytes.bytes, text, length) == 0;
}

uint32_t jui_catalog_slot(JuiBytes catalog_id) {
    if (catalog_id.length == 0 || equal_text(catalog_id, basic_catalog_id, sizeof basic_catalog_id - 1)) {
        return jui_catalog_basic;
    }
    return jui_row_none;
}

JuiBytes jui_surface_id(const JuiTables *tables, uint32_t surface) {
    JuiBytes none = {0, 0};
    if (surface >= jui_surface_cap || tables->surface_active[surface] == 0) {
        return none;
    }
    JuiBytes identifier = {tables->surface_id[surface], tables->surface_id_length[surface]};
    return identifier;
}

uint32_t jui_surface_find(const JuiTables *tables, JuiBytes surface_id) {
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        JuiBytes identifier = jui_surface_id(tables, surface);
        bool same = identifier.length == surface_id.length && memcmp(identifier.bytes, surface_id.bytes, identifier.length) == 0;
        if (tables->surface_active[surface] != 0 && same) {
            return surface;
        }
    }
    return jui_row_none;
}

uint32_t jui_surface_catalog(const JuiTables *tables, uint32_t surface) {
    return surface < jui_surface_cap ? tables->surface_catalog[surface] : jui_row_none;
}

static uint32_t free_surface(const JuiTables *tables) {
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        if (tables->surface_active[surface] == 0) {
            return surface;
        }
    }
    return jui_row_none;
}

static JuiTablesStatus surface_check(const JuiTables *tables, JuiBytes surface_id, uint32_t catalog) {
    if (surface_id.length == 0 || surface_id.length > jui_surface_id_bytes) {
        return jui_tables_invalid;
    }
    if (jui_surface_find(tables, surface_id) != jui_row_none) {
        return jui_tables_exists;
    }
    return catalog == jui_row_none ? jui_tables_unknown_catalog : jui_tables_ok;
}

JuiTablesStatus jui_surface_create(JuiTables *tables, JuiBytes surface_id, JuiBytes catalog_id, uint32_t *surface) {
    uint32_t catalog = jui_catalog_slot(catalog_id);
    JuiTablesStatus status = surface_check(tables, surface_id, catalog);
    if (status != jui_tables_ok) {
        return status;
    }
    *surface = free_surface(tables);
    if (*surface == jui_row_none) {
        return jui_tables_full;
    }
    memcpy(tables->surface_id[*surface], surface_id.bytes, surface_id.length);
    tables->surface_id_length[*surface] = surface_id.length;
    tables->surface_catalog[*surface] = catalog;
    tables->surface_active[*surface] = 1;
    return jui_tables_ok;
}

void jui_surface_delete(JuiTables *tables, uint32_t surface) {
    if (surface >= jui_surface_cap) {
        return;
    }
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        if (tables->surface[row] == surface && jui_component_id(tables, row).length > 0) {
            jui_component_remove(tables, surface, jui_component_id(tables, row));
        }
    }
    tables->surface_active[surface] = 0;
}

bool jui_children_next(JuiBytes children, uint32_t *offset, JuiBytes *identifier) {
    if (children.length == 0 || children.bytes[0] != jui_children_tag_list) {
        return false;
    }
    uint32_t position = *offset == 0 ? 1 : *offset;
    if (position >= children.length) {
        return false;
    }
    *identifier = block_span(children, &position);
    *offset = position;
    return identifier->length > 0;
}

bool jui_children_template(JuiBytes children, JuiBytes *identifier, JuiBytes *path) {
    if (children.length == 0 || children.bytes[0] != jui_children_tag_template) {
        return false;
    }
    uint32_t position = 1;
    *identifier = block_span(children, &position);
    *path = block_span(children, &position);
    return identifier->length > 0;
}
