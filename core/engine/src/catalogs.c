#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"

enum {
    word_bits = 32,
    hint_bytes = 4,
    function_name_cap = 256
};

void catalogs_reset(JuiEngine *engine) {
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        engine->catalog_of[slot] = jui_catalog_count;
        engine->catalog_hash[slot] = 0;
        engine->catalog_name_length[slot] = 0;
        engine->packages[slot] = 0;
    }
    engine->catalog_wanted = 0;
    engine->routing.names.count = 0;
    engine->routing.names.dropped = 0;
    jui_eval_route_reset(&engine->routing);
    engine->size_hints.count = 0;
    engine->size_hints.dropped = 0;
}

static void drop_hints(JuiSizeHints *table, uint32_t slot) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < table->count; i++) {
        if (table->hints[i].catalog != slot) {
            table->hints[kept] = table->hints[i];
            kept++;
        }
    }
    table->count = kept;
}

static void keep_hint(JuiSizeHints *table, uint32_t slot, uint32_t kind, const uint8_t *pair) {
    JuiSizeHint hint = {0, 0, slot, kind};
    memcpy(&hint.width, pair, sizeof hint.width);
    memcpy(&hint.height, pair + sizeof hint.width, sizeof hint.height);
    if (hint.width == 0 && hint.height == 0) {
        return;
    }
    table->dropped += table->count < jui_size_hint_cap ? 0 : 1;
    if (table->count < jui_size_hint_cap) {
        table->hints[table->count] = hint;
        table->count++;
    }
}

static bool keep_hints(JuiEngine *engine, const RecordsCatalog *record) {
    uint32_t types = record->size_hints.length / hint_bytes;
    if (record->size_hints.length % hint_bytes != 0 || types > record->type_count || types > records_cap_type) {
        return false;
    }
    const uint8_t *bytes = records_span_bytes(&record->header, record->size_hints);
    drop_hints(&engine->size_hints, record->catalog);
    for (uint32_t kind = 0; kind < types; kind++) {
        keep_hint(&engine->size_hints, record->catalog, kind, bytes + kind * hint_bytes);
    }
    return true;
}

SdkSize catalogs_hint(const JuiEngine *engine, uint32_t slot, uint32_t kind) {
    const JuiSizeHints *table = &engine->size_hints;
    for (uint32_t i = 0; i < table->count; i++) {
        if (table->hints[i].catalog == slot && table->hints[i].kind == kind) {
            return sdk_size(table->hints[i].width, table->hints[i].height);
        }
    }
    return 0;
}

static uint32_t low_word(uint64_t value) {
    uint32_t word = 0;
    for (uint32_t bit = 0; bit < word_bits; bit++) {
        word |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return word;
}

static bool names_ended(const RecordsCatalog *record) {
    const uint8_t *bytes = records_span_bytes(&record->header, record->functions);
    return record->functions.length == 0 || bytes[record->functions.length - 1] == 0;
}

static void keep_names(JuiEngine *engine, const RecordsCatalog *record) {
    const uint8_t *bytes = records_span_bytes(&record->header, record->functions);
    uint32_t start = 0;
    jui_eval_names_drop(&engine->routing.names, record->catalog);
    for (uint32_t end = 0; end < record->functions.length; end++) {
        if (bytes[end] == 0) {
            JuiBytes name = {bytes + start, end - start};
            jui_eval_names_add(&engine->routing.names, record->catalog, name);
            start = end + 1;
        }
    }
}

JuiApplyStatus catalogs_announce(JuiEngine *engine, const RecordsCatalog *record) {
    JuiBytes name = {records_span_bytes(&record->header, record->catalog_id), record->catalog_id.length};
    uint32_t slot = record->catalog;
    bool sound = slot < records_cap_catalog && name.length <= jui_catalog_name_bytes && names_ended(record);
    if (!sound || !keep_hints(engine, record)) {
        return jui_apply_malformed;
    }
    keep_names(engine, record);
    bool basic = parts_catalog_named(name) == jui_catalog_basic;
    engine->catalog_of[slot] = basic ? jui_catalog_basic : jui_catalog_basic + 1 + slot;
    engine->catalog_hash[slot] = low_word(record->catalog_hash);
    engine->packages[slot] = 0;
    memcpy(engine->catalog_name[slot], name.bytes, name.length);
    engine->catalog_name_length[slot] = name.length;
    engine->catalog_wanted = basic ? engine->catalog_wanted & ~(1u << slot) : engine->catalog_wanted | 1u << slot;
    return jui_apply_ok;
}

uint32_t jui_engine_wanted_catalog(JuiEngine *engine, JuiBytes *name) {
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        if ((engine->catalog_wanted >> slot & 1) != 0) {
            engine->catalog_wanted &= ~(1u << slot);
            name->bytes = engine->catalog_name[slot];
            name->length = engine->catalog_name_length[slot];
            return slot;
        }
    }
    return RECORDS_NONE;
}

static bool callable(const SdkPackage *package) {
    if (package->function_count > 0 && (package->functions == 0 || package->texts == 0)) {
        return false;
    }
    for (uint32_t i = 0; i < package->function_count; i++) {
        if (package->functions[i].call == 0 || package->functions[i].name >= package->text_count) {
            return false;
        }
    }
    return package->text_count == 0 || package->texts != 0;
}

static bool shaped(const SdkPackage *package) {
    bool parts = package->component_count > 0;
    if ((parts && package->components == 0) || (!parts && package->function_count == 0) || !callable(package)) {
        return false;
    }
    for (uint32_t i = 0; i < package->component_count; i++) {
        if (package->components[i].measure == 0 || package->components[i].paint == 0) {
            return false;
        }
    }
    return true;
}

static bool binds(const JuiEngine *engine, uint32_t slot, const SdkPackage *package) {
    bool own = engine->catalog_of[slot] == jui_catalog_basic + 1 + slot;
    bool basic = engine->catalog_of[slot] == jui_catalog_basic && package->component_count == 0 && package->catalog_hash != 0;
    return (own || basic) && engine->catalog_hash[slot] == package->catalog_hash;
}

static JuiBytes function_name(const SdkPackage *package, uint32_t text) {
    const char *chars = package->texts[text];
    JuiBytes name = {0, 0};
    while (chars != 0 && name.length < function_name_cap && chars[name.length] != 0) {
        name.length++;
    }
    memcpy(&name.bytes, &chars, sizeof chars);
    return name;
}

static void keep_functions(JuiEngine *engine, uint32_t slot, const SdkPackage *package) {
    for (uint32_t i = 0; slot < records_cap_catalog && i < package->function_count; i++) {
        jui_eval_names_add(&engine->routing.names, slot, function_name(package, package->functions[i].name));
    }
}

JuiPackageStatus jui_engine_register(JuiEngine *engine, const SdkPackage *package) {
    if (package == 0) {
        return jui_package_bounds;
    }
    if (package->abi_hash != sdk_abi_hash) {
        return jui_package_abi;
    }
    if (!shaped(package)) {
        return jui_package_shape;
    }
    bool bound = false;
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bool match = binds(engine, slot, package);
        engine->packages[slot] = match ? package : engine->packages[slot];
        bound = bound || match;
        keep_functions(engine, match ? slot : records_cap_catalog, package);
    }
    return bound ? jui_package_ok : jui_package_catalog;
}
