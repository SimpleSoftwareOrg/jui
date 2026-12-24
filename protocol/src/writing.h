#ifndef JUI_PROTOCOL_WRITING_H
#define JUI_PROTOCOL_WRITING_H

#include "protocol/src/answer.h"

typedef struct {
    uint32_t kind;
    double number;
    ProtocolText text;
} FlatValue;

uint32_t outbox_is_full(Protocol *protocol);
uint32_t flat_put(Protocol *protocol, uint32_t place, uint8_t byte);
bool flat_record(Protocol *protocol, uint32_t path_length, const FlatValue *value);
void writer_key(ProtocolWriter *writer, const ProtocolText *name, bool *written);
void answer_names(ProtocolWriter *writer, const AnswerRows *rows);

#endif
