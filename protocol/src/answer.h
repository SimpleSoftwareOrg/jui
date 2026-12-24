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
    uint32_t count;
} AnswerRow;

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t first;
    uint32_t count;
    bool listed;
} AnswerRows;

void name_component(Protocol *protocol, uint32_t place);
extern const char answer_unknown[];

void answer_open(Protocol *protocol);
uint32_t answer_close(Protocol *protocol);
void answer_wrong(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row);
bool answer_value(Protocol *protocol, const AnswerPlace *place, const AnswerValue *value, const AnswerRow *row);
void answer_catalog(Protocol *protocol, const ProtocolText *type);
void answer_plain(Protocol *protocol, const AnswerPlace *place, const char *text);

#endif
