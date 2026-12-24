#include "protocol/src/told.h"

#include <stddef.h>
#include <string.h>

enum { literal_shown = 48, names_room = 24, lead_mask = 0xC0, lead_rest = 0x80 };

static const char *const shape_names[] = {
    [shape_null] = "null",
    [shape_string] = "",
    [shape_number] = "a number",
    [shape_boolean] = "a boolean",
    [shape_dynamic] = "a call",
    [shape_object] = "an object",
    [shape_list] = "a list",
    [shape_children] = "a list of ids",
    [shape_path] = "a path",
};

static const char *const kind_names[catalog_kind_count] = {
    [catalog_kind_any] = "a value",
    [catalog_kind_string] = "a string",
    [catalog_kind_number] = "a number",
    [catalog_kind_boolean] = "true or false",
    [catalog_kind_dynamic_string] = "a string",
    [catalog_kind_dynamic_number] = "a number",
    [catalog_kind_dynamic_boolean] = "true or false",
    [catalog_kind_dynamic_string_list] = "a list of strings",
    [catalog_kind_dynamic_value] = "a value",
    [catalog_kind_component_id] = "the id of a component",
    [catalog_kind_component_list] = "a list of component ids",
    [catalog_kind_child_list] = "a list of component ids or {\"componentId\", \"path\"}",
    [catalog_kind_action] = "{\"event\"} or {\"functionCall\"}",
    [catalog_kind_enum] = "one of ",
    [catalog_kind_dynamic_enum] = "one of ",
    [catalog_kind_object] = "an object",
    [catalog_kind_array] = "a list",
    [catalog_kind_void] = "a value",
    [catalog_kind_validation] = "a value",
    [catalog_kind_binding] = "{\"@path\"}",
};

void told_open(Protocol *protocol) {
    protocol->message.told_used = 0;
}

static ProtocolWriter sentence(Protocol *protocol, const ToldPlace *place) {
    ProtocolMessage *message = &protocol->message;
    ProtocolWriter writer = {message->told + message->told_used, protocol_told_cap - message->told_used, 0, false};
    writer_text(&writer, message->told_used > 0 ? "; \"" : "\"");
    writer_raw(&writer, place->key.bytes, place->key.length);
    if (place->item != RECORDS_NONE) {
        writer_text(&writer, "/");
        writer_unsigned(&writer, place->item, 1);
    }
    if (place->member.length > 0) {
        writer_text(&writer, "/");
        writer_raw(&writer, place->member.bytes, place->member.length);
    }
    writer_text(&writer, "\" is ");
    return writer;
}

static void keep(Protocol *protocol, const ProtocolWriter *writer) {
    protocol->message.told_used += writer->failed ? 0 : writer->used;
}

static void name_next(ProtocolWriter *writer, bool first, ProtocolText name) {
    if (writer->capacity - writer->used > name.length + names_room) {
        writer_text(writer, first ? "" : ", ");
        writer_raw(writer, name.bytes, name.length);
    }
}

static void row_names(ProtocolWriter *writer, const ToldRows *rows) {
    for (uint32_t i = 0; i < rows->count; i++) {
        name_next(writer, i == 0, catalog_text(rows->catalog, rows->catalog->properties[rows->first + i].name));
    }
}

static uint32_t shown_bytes(const ProtocolText *text) {
    uint32_t shown = text->length < literal_shown ? text->length : literal_shown;
    while (shown < text->length && shown > 0 && (text->bytes[shown] & lead_mask) == lead_rest) {
        shown--;
    }
    return shown;
}

static void put_value(Protocol *protocol, ProtocolWriter *writer, const ToldValue *value) {
    double number = 0;
    if (value->shape == shape_string) {
        uint32_t shown = shown_bytes(&value->literal);
        writer_text(writer, "\"");
        writer_raw(writer, value->literal.bytes, shown);
        writer_text(writer, shown < value->literal.length ? "...\"" : "\"");
    } else if (value->shape == shape_number && value->literal.length == sizeof number) {
        memcpy(&number, value->literal.bytes, sizeof number);
        writer_number(writer, number, protocol->limbs);
    } else {
        writer_text(writer, shape_names[value->shape]);
    }
}

static void put_wanted(ProtocolWriter *writer, const ToldRow *row) {
    const ProtocolCatalog *catalog = row->catalog;
    const CatalogProperty *property = &catalog->properties[row->row];
    static const ProtocolText none = {NULL, 0};
    uint32_t kind = property->kind < catalog_kind_count ? property->kind : catalog_kind_any;
    writer_text(writer, kind_names[kind]);
    if (kind == catalog_kind_enum || kind == catalog_kind_dynamic_enum) {
        for (uint32_t i = 0; i < property->count; i++) {
            name_next(writer, i == 0, catalog_text(catalog, catalog->names[property->first + i]));
        }
    } else if ((property->flags & catalog_property_members) != 0) {
        writer_text(writer, " with ");
        row_names(writer, &(ToldRows){catalog, property->first, property->count});
    }
    bool binds = kind != catalog_kind_binding && kind_takes(catalog, property, shape_path, &none);
    writer_text(writer, binds ? " or {\"@path\"}" : "");
}

void told_plain(Protocol *protocol, const ToldPlace *place, const char *text) {
    ProtocolWriter writer = sentence(protocol, place);
    writer_text(&writer, text);
    keep(protocol, &writer);
}

void told_unknown(Protocol *protocol, const ToldPlace *place, const ToldRows *rows) {
    ProtocolWriter writer = sentence(protocol, place);
    writer_text(&writer, "unknown; one of ");
    row_names(&writer, rows);
    keep(protocol, &writer);
}

void told_wrong(Protocol *protocol, const ToldPlace *place, const ToldValue *value, const ToldRow *row) {
    ProtocolWriter writer = sentence(protocol, place);
    put_value(protocol, &writer, value);
    writer_text(&writer, "; ");
    put_wanted(&writer, row);
    keep(protocol, &writer);
}

static const CatalogBound *bound_at(const ToldRow *row) {
    const ProtocolCatalog *catalog = row->catalog;
    for (uint32_t i = 0; i < catalog->bound_count; i++) {
        if (catalog->bounds[i].row == row->row) {
            return &catalog->bounds[i];
        }
    }
    return NULL;
}

static bool below(const CatalogBound *bound, double value) {
    if ((bound->flags & catalog_bound_minimum) == 0) {
        return false;
    }
    return (bound->flags & catalog_bound_exclusive_minimum) != 0 ? value <= bound->minimum : value < bound->minimum;
}

static bool above(const CatalogBound *bound, double value) {
    if ((bound->flags & catalog_bound_maximum) == 0) {
        return false;
    }
    return (bound->flags & catalog_bound_exclusive_maximum) != 0 ? value >= bound->maximum : value > bound->maximum;
}

bool told_bound(Protocol *protocol, const ToldPlace *place, double value, const ToldRow *row) {
    const CatalogBound *bound = bound_at(row);
    bool under = bound != NULL && below(bound, value);
    if (bound == NULL || (!under && !above(bound, value))) {
        return false;
    }
    bool exclusive = (bound->flags & (under ? catalog_bound_exclusive_minimum : catalog_bound_exclusive_maximum)) != 0;
    const char *words = under ? (exclusive ? "; more than " : "; at least ") : (exclusive ? "; less than " : "; at most ");
    ProtocolWriter writer = sentence(protocol, place);
    writer_number(&writer, value, protocol->limbs);
    writer_text(&writer, words);
    writer_number(&writer, under ? bound->minimum : bound->maximum, protocol->limbs);
    keep(protocol, &writer);
    return true;
}
