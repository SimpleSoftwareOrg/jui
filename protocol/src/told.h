#ifndef JUI_PROTOCOL_SRC_TOLD_H
#define JUI_PROTOCOL_SRC_TOLD_H

#include "protocol/src/internal.h"

typedef struct {
    ProtocolText key;
    uint32_t item;
    ProtocolText member;
} ToldPlace;

typedef struct {
    uint32_t shape;
    ProtocolText literal;
} ToldValue;

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t row;
} ToldRow;

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t first;
    uint32_t count;
} ToldRows;

void told_open(Protocol *protocol);
void told_unknown(Protocol *protocol, const ToldPlace *place, const ToldRows *rows);
void told_wrong(Protocol *protocol, const ToldPlace *place, const ToldValue *value, const ToldRow *row);
bool told_bound(Protocol *protocol, const ToldPlace *place, double value, const ToldRow *row);
void told_plain(Protocol *protocol, const ToldPlace *place, const char *text);

#endif
