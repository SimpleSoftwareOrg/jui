#ifndef JUI_CORE_EXPR_SRC_SPELL_H
#define JUI_CORE_EXPR_SRC_SPELL_H

#include "format.h"

enum { spell_entry = 2 };

typedef struct {
    JuiExpr *expr;
    const JuiData *data;
    uint32_t used;
    bool fine;
} SpellWalk;

void spell_push(SpellWalk *walk, uint32_t tag, uint32_t ref);
void spell_put(SpellWalk *walk, const uint8_t *bytes, uint32_t length);
void spell_byte(SpellWalk *walk, uint8_t byte);
void spell_string(SpellWalk *walk, JuiBytes text);

#endif
