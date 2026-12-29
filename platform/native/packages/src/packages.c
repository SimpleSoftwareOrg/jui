#include "platform/native/packages/packages.h"

#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"

static const char refusal_text[] = "Catalog not linked into this app: ";

enum { refusal_length = sizeof refusal_text - 1 };

static bool same_name(const char *catalog_id, JuiBytes name) {
    size_t length = strlen(catalog_id);
    return length == name.length && (length == 0 || memcmp(catalog_id, name.bytes, length) == 0);
}

static const char *entry_id(const PackagesEntry *entry) {
    return entry->catalog_id != NULL ? entry->catalog_id : entry->catalog != NULL ? entry->catalog->catalog_id : "";
}

__attribute__((noinline, minsize)) const PackagesEntry *packages_find(const PackagesList *list, JuiBytes name) {
    for (uint32_t i = 0; i < list->count; i++) {
        if (same_name(entry_id(&list->entries[i]), name)) {
            return &list->entries[i];
        }
    }
    return NULL;
}

static const char *type_name(const PackagesEntry *entry, uint32_t type) {
    if (entry->catalog != NULL && type < entry->catalog->type_count) {
        return entry->catalog->strings + entry->catalog->types[type].name;
    }
    if (strcmp(entry_id(entry), jui_basic_catalog_id) == 0 && type < jui_basic_kind_count) {
        return jui_basic_names_text + jui_basic_types[type].name;
    }
    return NULL;
}

static bool add_names(const PackagesEntry *entry, PackagesProtocol *out, uint32_t *used) {
    if (entry->type_count > packages_name_cap - *used || entry->type_count > records_cap_type) {
        return false;
    }
    for (uint32_t type = 0; type < entry->type_count; type++) {
        const char *name = entry->type_names != NULL ? entry->type_names[type] : type_name(entry, type);
        if (entry->type_names == NULL && name == NULL) {
            return false;
        }
        out->names[*used + type] = name;
    }
    *used += entry->type_count;
    return true;
}

static const ProtocolCatalog *generated(const char *catalog_id) {
    for (uint32_t i = 0; i < protocol_catalog_default_count; i++) {
        if (strcmp(protocol_catalog_defaults[i]->catalog_id, catalog_id) == 0) {
            return protocol_catalog_defaults[i];
        }
    }
    return NULL;
}

static const ProtocolCatalog *link_catalog(const PackagesEntry *entry, ProtocolCatalog *open) {
    const char *catalog_id = entry_id(entry);
    const ProtocolCatalog *known = entry->catalog != NULL ? entry->catalog : generated(catalog_id);
    ProtocolCatalog catalog = {0};
    catalog.catalog_id = catalog_id;
    catalog.version = "1.0";
    catalog.flags = catalog_open_components | catalog_open_functions;
    *open = catalog;
    return known != NULL ? known : open;
}

__attribute__((minsize)) bool packages_protocol(const PackagesList *list, PackagesProtocol *out) {
    uint32_t used = 0;
    uint32_t count = 0;
    bool fits = list->count <= records_cap_catalog;
    for (uint32_t i = 0; fits && i < list->count; i++) {
        const PackagesEntry *entry = &list->entries[i];
        fits = add_names(entry, out, &used);
        out->linked[i] = link_catalog(entry, &out->catalogs[i]);
        count += fits ? 1 : 0;
    }
    out->config = (ProtocolConfig){false, out->linked, count};
    return fits;
}

static bool refuse(RecordsWriter *errors, JuiBytes name) {
    RecordsError *record = records_writer_start(errors, records_kind_error, RECORDS_NONE);
    if (record == NULL) {
        return false;
    }
    record->code = records_code_catalog_not_found;
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    uint8_t text[refusal_length + jui_catalog_name_bytes];
    uint32_t length = name.length < jui_catalog_name_bytes ? name.length : jui_catalog_name_bytes;
    memcpy(text, refusal_text, refusal_length);
    memcpy(text + refusal_length, name.bytes, length);
    record->message = records_writer_tail(errors, text, refusal_length + length);
    return records_writer_finish(errors) > 0;
}

static bool bound(JuiEngine *engine, const PackagesEntry *entry) {
    return entry != NULL && entry->package != NULL && jui_engine_register(engine, entry->package) == jui_package_ok;
}

PackagesVerdict packages_settle(JuiEngine *engine, const PackagesList *list, RecordsWriter *errors, JuiBytes *name) {
    if (jui_engine_wanted_catalog(engine, name) == RECORDS_NONE) {
        return packages_idle;
    }
    if (bound(engine, packages_find(list, *name))) {
        return packages_registered;
    }
    return refuse(errors, *name) ? packages_refused : packages_unsent;
}

uint32_t packages_bind(JuiEngine *engine, const PackagesList *list, uint32_t mask) {
    uint32_t count = 0;
    jui_eval_regex_set((mask & jui_eval_no_regex) != 0 ? NULL : regex_package());
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        JuiBytes name = {engine->catalog_name[slot], engine->catalog_name_length[slot]};
        bool wanted = (mask >> slot & 1u) != 0 && engine->packages[slot] == NULL;
        count += wanted && bound(engine, packages_find(list, name)) ? 1u : 0u;
    }
    return count;
}
