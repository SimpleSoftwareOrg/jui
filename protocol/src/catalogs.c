#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { size_hint_bytes = 4 };

void catalogs_open(Protocol *protocol, const ProtocolConfig *config) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    catalogs->configured = config->catalogs;
    catalogs->configured_count = config->catalogs == NULL ? 0 : config->catalog_count;
    catalogs->count = 0;
    catalogs->announced = 0;
    memset(catalogs->table, 0, sizeof catalogs->table);
    memset(catalogs->stamp, 0, sizeof catalogs->stamp);
    memset(catalogs->name_lengths, 0, sizeof catalogs->name_lengths);
}

ProtocolText catalog_name(const Protocol *protocol, uint32_t slot) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    ProtocolText text = {NULL, 0};
    if (slot < catalogs->count) {
        text.bytes = catalogs->names[slot];
        text.length = catalogs->name_lengths[slot];
    }
    return text;
}

bool catalog_configured(const Protocol *protocol, uint32_t slot) {
    return catalog_table(protocol, slot) != NULL;
}

static const ProtocolCatalog *configured_named(const Protocol *protocol, const ProtocolText *text) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    for (uint32_t i = 0; i < catalogs->configured_count; i++) {
        const char *catalog_id = catalogs->configured[i]->catalog_id;
        if (text_size(catalog_id) == text->length && (text->length == 0 || memcmp(catalog_id, text->bytes, text->length) == 0)) {
            return catalogs->configured[i];
        }
    }
    return NULL;
}

static uint32_t catalog_find(const Protocol *protocol, const ProtocolText *text) {
    for (uint32_t slot = 0; slot < protocol->catalogs.count; slot++) {
        ProtocolText name = catalog_name(protocol, slot);
        if (name.length == text->length && (text->length == 0 || memcmp(name.bytes, text->bytes, text->length) == 0)) {
            return slot;
        }
    }
    return RECORDS_NONE;
}

uint32_t catalog_add(Protocol *protocol, const ProtocolText *text) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    uint32_t slot = catalog_find(protocol, text);
    if (slot == RECORDS_NONE && catalogs->count < records_cap_catalog && text->length <= protocol_id_cap) {
        slot = catalogs->count;
        catalogs->count++;
        catalogs->table[slot] = configured_named(protocol, text);
        catalogs->stamp[slot] = protocol->message.transaction;
        catalogs->name_lengths[slot] = text->length;
        if (text->length > 0) {
            memcpy(catalogs->names[slot], text->bytes, text->length);
        }
    }
    if (slot != RECORDS_NONE) {
        protocol->message.catalogs_used |= (uint32_t)1 << slot;
    }
    return slot;
}

void catalog_rollback(Protocol *protocol) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    while (catalogs->count > 0 && catalogs->stamp[catalogs->count - 1] == protocol->message.transaction) {
        catalogs->count--;
    }
}

const ProtocolCatalog *catalog_table(const Protocol *protocol, uint32_t slot) {
    return slot < protocol->catalogs.count ? protocol->catalogs.table[slot] : NULL;
}

ProtocolText catalog_text(const ProtocolCatalog *catalog, uint32_t offset) {
    ProtocolText text = {(const uint8_t *)catalog->strings + offset, text_size(catalog->strings + offset)};
    return text;
}

static uint32_t major_length(const char *version) {
    uint32_t length = 0;
    while (version[length] != 0 && version[length] != '.') {
        length++;
    }
    return length;
}

bool catalog_usable(const Protocol *protocol, uint32_t slot) {
    const ProtocolCatalog *catalog = catalog_table(protocol, slot);
    const char *version = protocol_version_name(protocol);
    if (catalog == NULL || version == NULL) {
        return false;
    }
    uint32_t length = major_length(version);
    return major_length(catalog->version) == length && memcmp(catalog->version, version, length) == 0;
}

uint32_t catalog_type(const ProtocolCatalog *catalog, const ProtocolText *type) {
    for (uint32_t i = 0; i < catalog->type_count && i < records_cap_type; i++) {
        ProtocolText name = catalog_text(catalog, catalog->types[i].name);
        if (name.length == type->length && memcmp(name.bytes, type->bytes, type->length) == 0) {
            return i;
        }
    }
    return RECORDS_NONE;
}

uint32_t catalog_function(const ProtocolCatalog *catalog, const ProtocolText *name) {
    for (uint32_t i = 0; i < catalog->function_count && i < records_cap_function; i++) {
        ProtocolText known = catalog_text(catalog, catalog->functions[i].name);
        if (known.length == name->length && memcmp(known.bytes, name->bytes, name->length) == 0) {
            return i;
        }
    }
    return RECORDS_NONE;
}

uint32_t catalog_member(const ProtocolCatalog *catalog, uint32_t first, uint32_t count, const ProtocolText *key) {
    for (uint32_t i = 0; i < count && i < records_cap_key; i++) {
        ProtocolText name = catalog_text(catalog, catalog->properties[first + i].name);
        if (name.length == key->length && memcmp(name.bytes, key->bytes, key->length) == 0) {
            return i;
        }
    }
    return RECORDS_NONE;
}

uint32_t catalog_slot(const ProtocolCatalog *catalog, uint32_t first, uint32_t index) {
    uint32_t slot = catalog->properties[first + index].slot;
    return slot < records_accessibility_label ? slot : RECORDS_NONE;
}

const ProtocolCatalog *catalog_names_owner(const ProtocolCatalog *catalog, const CatalogProperty *property) {
    return (property->flags & catalog_property_basic_names) != 0 ? &protocol_catalog_basic : catalog;
}

uint32_t catalog_listed_at(const ProtocolCatalog *catalog, uint32_t first, uint32_t count, const ProtocolText *text) {
    for (uint32_t i = 0; i < count; i++) {
        ProtocolText name = catalog_text(catalog, catalog->names[first + i]);
        if (name.length == text->length && memcmp(name.bytes, text->bytes, text->length) == 0) {
            return i;
        }
    }
    return RECORDS_NONE;
}

bool catalog_listed(const ProtocolCatalog *catalog, uint32_t first, uint32_t count, const ProtocolText *text) {
    return catalog_listed_at(catalog, first, count, text) != RECORDS_NONE;
}

static bool announce_one(Protocol *protocol, uint32_t slot) {
    RecordsCatalog *record = outbox_start(&protocol->outbox, records_kind_catalog);
    if (record == NULL) {
        return false;
    }
    ProtocolText name = catalog_name(protocol, slot);
    record->catalog = slot;
    const ProtocolCatalog *catalog = catalog_table(protocol, slot);
    record->type_count = catalog != NULL ? catalog->type_count : 0;
    record->catalog_hash = catalog != NULL ? catalog->hash : 0;
    record->catalog_id = outbox_tail(&protocol->outbox, name.bytes, name.length);
    bool hinted = catalog != NULL && catalog->size_hints != NULL;
    uint32_t hint_bytes = hinted ? catalog->type_count * size_hint_bytes : 0;
    record->size_hints = outbox_tail(&protocol->outbox, hinted ? catalog->size_hints : NULL, hint_bytes);
    return outbox_finish(&protocol->outbox);
}

bool catalog_announce(Protocol *protocol) {
    uint32_t waiting = protocol->message.catalogs_used & ~protocol->catalogs.announced;
    for (uint32_t slot = 0; slot < protocol->catalogs.count; slot++) {
        if (((waiting >> slot) & 1) != 0 && !announce_one(protocol, slot)) {
            return false;
        }
    }
    return true;
}

void catalog_commit(Protocol *protocol) {
    protocol->catalogs.announced |= protocol->message.catalogs_used;
}

static bool named_earlier(const ProtocolCatalog *const *catalogs, uint32_t index) {
    for (uint32_t i = 0; i < index; i++) {
        if (strcmp(catalogs[i]->catalog_id, catalogs[index]->catalog_id) == 0) {
            return true;
        }
    }
    return false;
}

static bool extends_held(const ProtocolCatalogs *held, const ProtocolCatalog *const *catalogs, uint32_t count) {
    bool fits = catalogs != NULL && count >= held->configured_count;
    for (uint32_t i = 0; fits && i < held->configured_count; i++) {
        fits = catalogs[i] == held->configured[i];
    }
    for (uint32_t i = held->configured_count; fits && i < count; i++) {
        fits = catalogs[i] != NULL && !named_earlier(catalogs, i);
    }
    return fits;
}

uint32_t protocol_add_catalogs(Protocol *protocol, const ProtocolCatalog *const *catalogs, uint32_t count) {
    ProtocolCatalogs *held = &protocol->catalogs;
    bool settled = held->configured_count > 0 && protocol_idle(protocol);
    if (!settled || !extends_held(held, catalogs, count)) {
        return records_code_catalog_error;
    }
    held->configured = catalogs;
    held->configured_count = count;
    return 0;
}
