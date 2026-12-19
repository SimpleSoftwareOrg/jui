#include "platform/android/packages/packages.h"

#include <string.h>

#include "core/engine/engine.h"

static const char refusal_text[] = "Catalog not linked into this app: ";

enum { refusal_length = sizeof refusal_text - 1 };

static bool same_name(const char *catalog_id, JuiBytes name) {
    size_t length = strlen(catalog_id);
    return length == name.length && (length == 0 || memcmp(catalog_id, name.bytes, length) == 0);
}

const PackagesEntry *packages_find(const PackagesList *list, JuiBytes name) {
    for (uint32_t i = 0; i < list->count; i++) {
        if (same_name(list->entries[i].catalog_id, name)) {
            return &list->entries[i];
        }
    }
    return NULL;
}

static bool add_names(const PackagesEntry *entry, PackagesProtocol *out, uint32_t *used) {
    if (entry->type_count > packages_name_cap - *used || entry->type_count > records_cap_type) {
        return false;
    }
    for (uint32_t type = 0; type < entry->type_count; type++) {
        out->names[*used + type] = entry->type_names[type];
    }
    *used += entry->type_count;
    return true;
}

bool packages_protocol(const PackagesList *list, PackagesProtocol *out) {
    uint32_t used = 0;
    uint32_t count = 0;
    bool fits = list->count <= records_cap_catalog;
    for (uint32_t i = 0; fits && i < list->count; i++) {
        const PackagesEntry *entry = &list->entries[i];
        ProtocolCatalog catalog = {entry->catalog_id, out->names + used, NULL, entry->type_count};
        fits = entry->type_names != NULL && add_names(entry, out, &used);
        out->catalogs[i] = catalog;
        count += fits ? 1 : 0;
    }
    out->config = (ProtocolConfig){false, out->catalogs, count};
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
