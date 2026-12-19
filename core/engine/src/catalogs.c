#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"

enum {
    word_bits = 32
};

void catalogs_reset(JuiEngine *engine) {
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        engine->catalog_of[slot] = jui_catalog_count;
        engine->catalog_hash[slot] = 0;
        engine->catalog_name_length[slot] = 0;
        engine->packages[slot] = 0;
    }
    engine->catalog_wanted = 0;
}

static uint32_t low_word(uint64_t value) {
    uint32_t word = 0;
    for (uint32_t bit = 0; bit < word_bits; bit++) {
        word |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return word;
}

JuiApplyStatus catalogs_announce(JuiEngine *engine, const RecordsCatalog *record) {
    JuiBytes name = {records_span_bytes(&record->header, record->catalog_id), record->catalog_id.length};
    uint32_t slot = record->catalog;
    if (slot >= records_cap_catalog || name.length > jui_catalog_name_bytes) {
        return jui_apply_malformed;
    }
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
        bool match = engine->catalog_of[slot] == jui_catalog_basic + 1 + slot && engine->catalog_hash[slot] == package->catalog_hash;
        engine->packages[slot] = match ? package : engine->packages[slot];
        bound = bound || match;
    }
    return bound ? jui_package_ok : jui_package_catalog;
}
