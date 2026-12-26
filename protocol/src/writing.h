#ifndef JUI_PROTOCOL_WRITING_H
#define JUI_PROTOCOL_WRITING_H

#include "protocol/src/answer.h"

typedef struct {
    uint32_t kind;
    double number;
    ProtocolText text;
} FlatValue;

static inline uint32_t outbox_is_full(Protocol *protocol) {
    return protocol_fail(protocol, records_code_validation_failed, limit_message);
}
bool flat_record(Protocol *protocol, uint32_t path_length, const FlatValue *value);
uint32_t list_open(Protocol *protocol);
uint32_t list_add(Protocol *protocol, const ProtocolText *text);
uint32_t list_end(Protocol *protocol, uint32_t count);
uint32_t children_template(Protocol *protocol, const ProtocolText *ident, const ProtocolText *path);
void writer_key(ProtocolWriter *writer, const ProtocolText *name, bool *written);
void answer_names(ProtocolWriter *writer, const AnswerRows *rows);

#endif
