#include "protocol/src/answer.h"

#include <stddef.h>
#include <string.h>

enum { literal_shown = 48, names_room = 24, left_room = 32, words_exclusive = 2 };

static const char *const shape_names[] = {
    [shape_null] = "null",
    [shape_string] = "a string",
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

void answer_open(Protocol *protocol) {
    protocol->message.answer_used = 0;
    protocol->message.answer_count = 0;
    protocol->message.answer_left = 0;
    protocol->message.answer_spare = 0;
}

static void put_end(ProtocolMessage *message, bool taken) {
    ProtocolWriter writer = {message->said + message->answer_used, left_room, 0, false};
    if (message->answer_left > 0) {
        writer_text(&writer, "; and ");
        writer_unsigned(&writer, message->answer_left, 1);
        writer_text(&writer, " more");
    }
    writer_text(&writer, taken ? "; left out" : "");
    message->answer_used += writer.used;
}

uint32_t answer_close(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    bool taken = message->answer_count == message->answer_spare;
    if (message->answer_count == 0) {
        return 0;
    }
    put_end(message, taken);
    if (message->answer_count > 1) {
        place_path(protocol, &(ProtocolPlace){message->components, {NULL, 0}, {NULL, 0}, RECORDS_NONE});
    }
    return taken ? protocol_tell(protocol) : protocol_fail_here(protocol);
}

void answer_undrawn(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    ProtocolWriter writer = {message->said, protocol_answer_cap, 0, false};
    writer_text(&writer, "this type is not drawn yet; only its words and what is inside it are shown");
    message->answer_used = writer.used;
    place_path(protocol, &(ProtocolPlace){message->components, {NULL, 0}, {NULL, 0}, RECORDS_NONE});
    (void)protocol_tell(protocol);
}

static ProtocolWriter sentence(Protocol *protocol, const AnswerPlace *place) {
    ProtocolMessage *message = &protocol->message;
    const ProtocolResult *result = &message->result;
    ProtocolPlace whole = {message->components, {NULL, 0}, place->key, place->item};
    place_member(protocol, &whole, &place->member);
    ProtocolWriter writer = {message->said + message->answer_used, protocol_answer_cap - left_room - message->answer_used, 0, false};
    writer_text(&writer, message->answer_count > 0 ? "; \"" : "\"");
    writer_raw(&writer, result->path + result->key_start, result->path_length - result->key_start);
    writer_text(&writer, "\" is ");
    message->answer_count++;
    return writer;
}

static void keep(Protocol *protocol, const ProtocolWriter *writer) {
    protocol->message.answer_used += writer->failed ? 0 : writer->used;
    protocol->message.answer_left += writer->failed ? 1 : 0;
}

static void put_names(ProtocolWriter *writer, const AnswerRows *rows) {
    const ProtocolCatalog *catalog = rows->catalog;
    bool fits = true;
    for (uint32_t i = rows->first; fits && i < rows->first + rows->count; i++) {
        ProtocolText name = catalog_text(catalog, rows->listed ? catalog->names[i] : catalog->properties[i].name);
        fits = writer->capacity - writer->used > name.length + names_room;
        writer_text(writer, i == rows->first ? "" : ", ");
        writer_raw(writer, fits ? name.bytes : (const uint8_t *)"...", fits ? name.length : sizeof "..." - 1);
    }
}

static bool binds(const AnswerRow *row) {
    static const ProtocolText none = {NULL, 0};
    return kind_takes(row->catalog, &row->catalog->properties[row->row], shape_path, &none);
}

static bool listed(const AnswerRow *row) {
    uint32_t kind = row->catalog->properties[row->row].kind;
    return kind == catalog_kind_enum || kind == catalog_kind_dynamic_enum;
}

static void put_value(Protocol *protocol, ProtocolWriter *writer, const AnswerValue *value, const AnswerRow *row) {
    double number = 0;
    bool quoted = listed(row) || !binds(row);
    if (quoted && value->shape == shape_string && value->literal.length <= literal_shown) {
        writer_text(writer, "\"");
        writer_raw(writer, value->literal.bytes, value->literal.length);
        writer_text(writer, "\"");
    } else if (quoted && value->shape == shape_number && value->literal.length == sizeof number) {
        memcpy(&number, value->literal.bytes, sizeof number);
        writer_number(writer, number, protocol->limbs);
    } else {
        writer_text(writer, shape_names[value->shape]);
    }
}

static void put_wanted(ProtocolWriter *writer, const AnswerPlace *place, const AnswerRow *row) {
    const CatalogProperty *property = &row->catalog->properties[row->row];
    uint32_t kind = property->kind < catalog_kind_count ? property->kind : catalog_kind_any;
    kind = place->item != RECORDS_NONE && place->member.length == 0 ? catalog_kind_object : kind;
    writer_text(writer, kind_names[kind]);
    bool members = !listed(row) && (property->flags & catalog_property_members) != 0;
    writer_text(writer, members ? " with " : "");
    if (members || listed(row)) {
        put_names(writer, &(AnswerRows){row->catalog, property->first, property->count, !members});
    }
    writer_text(writer, kind != catalog_kind_binding && binds(row) ? " or {\"@path\"}" : "");
}

void answer_plain(Protocol *protocol, const AnswerPlace *place, const char *text, const AnswerRows *rows) {
    ProtocolWriter writer = sentence(protocol, place);
    writer_text(&writer, text);
    if (rows != NULL) {
        put_names(&writer, rows);
    }
    keep(protocol, &writer);
}

void answer_catalog(Protocol *protocol, const ProtocolText *type) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    uint32_t index = 0;
    while (index < catalogs->configured_count && catalog_type(catalogs->configured[index], type) == RECORDS_NONE) {
        index++;
    }
    if (index < catalogs->configured_count) {
        ProtocolWriter writer = {protocol->message.said, protocol_answer_cap, 0, false};
        writer_text(&writer, "send it with \"@catalogId\": \"");
        writer_text(&writer, catalogs->configured[index]->catalog_id);
        writer_text(&writer, "\"");
        keep(protocol, &writer);
    }
}

void answer_wrong(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row) {
    ProtocolWriter writer = sentence(protocol, place);
    put_value(protocol, &writer, value, row);
    writer_text(&writer, row->words != NULL ? row->words : "; ");
    if (row->words != NULL) {
        writer_number(&writer, row->limit, protocol->limbs);
    } else {
        put_wanted(&writer, place, row);
    }
    keep(protocol, &writer);
}

static const CatalogBound *bound_at(const AnswerRow *row) {
    const ProtocolCatalog *catalog = row->catalog;
    for (uint32_t i = 0; i < catalog->bound_count; i++) {
        if (catalog->bounds[i].row == row->row) {
            return &catalog->bounds[i];
        }
    }
    return NULL;
}

static bool past(const CatalogBound *bound, bool upper, double value) {
    uint32_t held = upper ? catalog_bound_maximum : catalog_bound_minimum;
    uint32_t exclusive = upper ? catalog_bound_exclusive_maximum : catalog_bound_exclusive_minimum;
    double over = upper ? value - bound->maximum : bound->minimum - value;
    return (bound->flags & held) != 0 && ((bound->flags & exclusive) != 0 ? over >= 0 : over > 0);
}

static bool tell_bound(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row) {
    static const char *const words[] = {"; at least ", "; at most ", "; more than ", "; less than "};
    const CatalogBound *bound = value->shape == shape_number && value->literal.length == sizeof(double) ? bound_at(row) : NULL;
    if (bound == NULL) {
        return false;
    }
    double number = 0;
    memcpy(&number, value->literal.bytes, sizeof number);
    uint32_t upper = past(bound, true, number) ? 1 : 0;
    if (upper == 0 && !past(bound, false, number)) {
        return false;
    }
    bool exclusive = (bound->flags & (upper != 0 ? catalog_bound_exclusive_maximum : catalog_bound_exclusive_minimum)) != 0;
    AnswerRow broken = {row->catalog, row->row, words[upper + (exclusive ? words_exclusive : 0)], upper != 0 ? bound->maximum : bound->minimum};
    answer_wrong(protocol, place, value, &broken);
    return true;
}

bool answer_value(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row) {
    if (kind_takes(row->catalog, &row->catalog->properties[row->row], value->shape, &value->literal)) {
        return tell_bound(protocol, place, value, row);
    }
    answer_wrong(protocol, place, value, row);
    return true;
}
