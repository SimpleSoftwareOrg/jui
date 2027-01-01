#ifndef JUI_PROTOCOL_SRC_ANSWER_H
#define JUI_PROTOCOL_SRC_ANSWER_H

#include "protocol/src/internal.h"

typedef struct {
    ProtocolText key;
    uint32_t item;
    ProtocolText member;
} AnswerPlace;

typedef struct {
    uint32_t shape;
    ProtocolText literal;
} AnswerValue;

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t row;
    const char *words;
    double limit;
} AnswerRow;

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t first;
    uint32_t count;
    bool listed;
} AnswerRows;

void name_component(Protocol *protocol, uint32_t place);
static inline void answer_open(Protocol *protocol) {
    protocol->message.answer_used = 0;
    protocol->message.answer_count = 0;
    protocol->message.answer_left = 0;
    protocol->message.answer_spare = 0;
}
__attribute__((warn_unused_result)) bool already_told(Protocol *protocol, uint32_t hash);
void protocol_tell_place(Protocol *protocol, const char *text, const ProtocolPlace *place);
void weights_look(Protocol *protocol);
void json_tell_left_out(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t answer_close(Protocol *protocol);
void answer_undrawn(Protocol *protocol);
__attribute__((warn_unused_result)) bool type_is_undrawn(const char *catalog, const char *type);
void answer_catalog(Protocol *protocol, const ProtocolText *type);
void answer_wrong(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row);
__attribute__((warn_unused_result)) bool answer_value(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value,
                                                      const AnswerRow *row);
__attribute__((warn_unused_result)) ProtocolText catalog_listed_name(const AnswerRows *rows, uint32_t index);
void answer_plain(Protocol *protocol, const AnswerPlace *place, const char *text, const AnswerRows *rows);

#endif
