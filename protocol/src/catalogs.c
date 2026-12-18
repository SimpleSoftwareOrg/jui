#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

void catalogs_open(Protocol *protocol, const ProtocolConfig *config) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    uint32_t count = config->catalog_count < records_cap_catalog ? config->catalog_count : records_cap_catalog;
    catalogs->configured = config->catalogs;
    catalogs->configured_count = config->catalogs == NULL ? 0 : count;
    catalogs->count = catalogs->configured_count;
    catalogs->announced = 0;
    memset(catalogs->stamp, 0, sizeof catalogs->stamp);
    memset(catalogs->name_lengths, 0, sizeof catalogs->name_lengths);
}

ProtocolText catalog_name(const Protocol *protocol, uint32_t slot) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    ProtocolText text = {catalogs->names[slot], catalogs->name_lengths[slot]};
    if (slot < catalogs->configured_count) {
        text.bytes = (const uint8_t *)catalogs->configured[slot].catalog_id;
        text.length = text_size(catalogs->configured[slot].catalog_id);
    }
    return text;
}

bool catalog_configured(const Protocol *protocol, uint32_t slot) {
    return slot < protocol->catalogs.configured_count;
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
    while (catalogs->count > catalogs->configured_count && catalogs->stamp[catalogs->count - 1] == protocol->message.transaction) {
        catalogs->count--;
    }
}

uint32_t catalog_type(const Protocol *protocol, uint32_t slot, const ProtocolText *type) {
    if (!catalog_configured(protocol, slot)) {
        return RECORDS_NONE;
    }
    const ProtocolCatalog *catalog = &protocol->catalogs.configured[slot];
    for (uint32_t i = 0; i < catalog->component_count && i < records_cap_type; i++) {
        const char *name = catalog->component_names[i];
        if (strlen(name) == type->length && memcmp(name, type->bytes, type->length) == 0) {
            return i;
        }
    }
    return RECORDS_NONE;
}

const char *const *catalog_required(const Protocol *protocol, uint32_t slot, uint32_t type) {
    const ProtocolCatalog *catalog = &protocol->catalogs.configured[slot];
    return catalog->required_properties == NULL ? NULL : catalog->required_properties[type];
}

static bool announce_one(Protocol *protocol, uint32_t slot) {
    RecordsCatalog *record = outbox_start(&protocol->outbox, records_kind_catalog);
    if (record == NULL) {
        return false;
    }
    ProtocolText name = catalog_name(protocol, slot);
    record->catalog = slot;
    record->type_count = catalog_configured(protocol, slot) ? protocol->catalogs.configured[slot].component_count : 0;
    record->catalog_hash = 0;
    record->catalog_id = outbox_tail(&protocol->outbox, name.bytes, name.length);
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
