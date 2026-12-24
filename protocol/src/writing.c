#include "protocol/src/writing.h"

#include <stddef.h>

enum { names_room = 24 };

uint32_t outbox_is_full(Protocol *protocol) {
    return protocol_fail(protocol, records_code_validation_failed, limit_message);
}

uint32_t flat_put(Protocol *protocol, uint32_t place, uint8_t byte) {
    if (place >= protocol_flat_path_cap) {
        protocol->outbox.failed = true;
        protocol->message.flat_failed = true;
        return place;
    }
    protocol->flat[place] = byte;
    return place + 1;
}

bool flat_record(Protocol *protocol, uint32_t path_length, const FlatValue *value) {
    RecordsDataWrite *record = outbox_start(&protocol->outbox, records_kind_data_write);
    if (record == NULL) {
        return false;
    }
    record->surface = RECORDS_NONE;
    record->value = value->kind;
    record->number = value->number;
    record->path = outbox_tail(&protocol->outbox, protocol->flat, path_length);
    record->text = outbox_tail(&protocol->outbox, value->text.bytes, value->text.length);
    return outbox_finish(&protocol->outbox);
}

void writer_key(ProtocolWriter *writer, const ProtocolText *name, bool *written) {
    writer_text(writer, *written ? "," : "");
    writer_string(writer, name->bytes, name->length);
    writer_raw(writer, ":", 1);
    *written = true;
}

void answer_names(ProtocolWriter *writer, const AnswerRows *rows) {
    const ProtocolCatalog *catalog = rows->catalog;
    bool fits = true;
    for (uint32_t i = rows->first; fits && i < rows->first + rows->count; i++) {
        ProtocolText name = catalog_text(catalog, rows->listed ? catalog->names[i] : catalog->properties[i].name);
        fits = writer->capacity - writer->used > name.length + names_room;
        writer_text(writer, i == rows->first ? "" : ", ");
        writer_raw(writer, fits ? name.bytes : (const uint8_t *)"...", fits ? name.length : sizeof "..." - 1);
    }
}
