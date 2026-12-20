#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

typedef struct {
    const ProtocolCatalog *catalog;
    const ConstantTree *tree;
    uint32_t first;
    uint32_t count;
} DefaultScope;

static ProtocolText default_text(const ProtocolCatalog *catalog, uint32_t row) {
    ProtocolText none = {NULL, 0};
    uint32_t offset = catalog->defaults[row];
    return offset == 0 ? none : catalog_text(catalog, offset - 1);
}

static bool member_present(const ConstantTree *tree, uint32_t object, const ProtocolText *name) {
    for (uint32_t key = tree->first[object]; key != tree_none; key = tree->next[tree->next[key]]) {
        ProtocolText text = constant_text(tree, key);
        if (text.length == name->length && (name->length == 0 || memcmp(text.bytes, name->bytes, name->length) == 0)) {
            return true;
        }
    }
    return false;
}

static void write_key(ProtocolWriter *writer, const ProtocolText *name, bool *written) {
    writer_text(writer, *written ? "," : "");
    writer_string(writer, name->bytes, name->length);
    writer_raw(writer, ":", 1);
    *written = true;
}

static void write_missing(ProtocolWriter *writer, const DefaultScope *scope, uint32_t object, bool *written) {
    for (uint32_t i = 0; i < scope->count; i++) {
        const CatalogProperty *row = &scope->catalog->properties[scope->first + i];
        ProtocolText name = catalog_text(scope->catalog, row->name);
        ProtocolText value = default_text(scope->catalog, scope->first + i);
        if (value.length > 0 && !member_present(scope->tree, object, &name)) {
            write_key(writer, &name, written);
            writer_raw(writer, value.bytes, value.length);
        }
    }
}

static void write_filled(ProtocolWriter *writer, const DefaultScope *scope, uint32_t object) {
    const ConstantTree *tree = scope->tree;
    bool written = false;
    writer_raw(writer, "{", 1);
    for (uint32_t key = tree->first[object]; key != tree_none; key = tree->next[tree->next[key]]) {
        ProtocolText name = constant_text(tree, key);
        write_key(writer, &name, &written);
        constant_write(writer, tree, tree->next[key]);
    }
    write_missing(writer, scope, object, &written);
    writer_raw(writer, "}", 1);
}

static void write_argument(ProtocolWriter *writer, const DefaultScope *scope, uint32_t key) {
    const ConstantTree *tree = scope->tree;
    ProtocolText name = constant_text(tree, key);
    uint32_t value = tree->next[key];
    uint32_t index = catalog_member(scope->catalog, scope->first, scope->count, &name);
    const CatalogProperty *row = index == RECORDS_NONE ? NULL : &scope->catalog->properties[scope->first + index];
    if (row == NULL || row->kind != catalog_kind_object || row->count == 0 || tree->ops[value].code != records_op_object) {
        constant_write(writer, tree, value);
        return;
    }
    DefaultScope members = {scope->catalog, tree, row->first, row->count};
    write_filled(writer, &members, value);
}

void defaults_write(ProtocolWriter *writer, const ProtocolCatalog *catalog, const CatalogFunction *entry, const ConstantTree *tree) {
    uint32_t root = tree->count - 1;
    if (catalog == NULL || entry == NULL || catalog->defaults == NULL || tree->ops[root].code != records_op_object) {
        constant_write(writer, tree, root);
        return;
    }
    DefaultScope scope = {catalog, tree, entry->first, entry->count};
    bool written = false;
    writer_raw(writer, "{", 1);
    for (uint32_t key = tree->first[root]; key != tree_none; key = tree->next[tree->next[key]]) {
        ProtocolText name = constant_text(tree, key);
        write_key(writer, &name, &written);
        write_argument(writer, &scope, key);
    }
    write_missing(writer, &scope, root, &written);
    writer_raw(writer, "}", 1);
}
