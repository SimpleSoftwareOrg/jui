#include "spell.h"

enum { spell_nibble_bits = 4, spell_nibble_mask = 15 };

static const uint8_t spell_hex[] = "0123456789abcdef";
static const uint8_t spell_short[] = "btnvfr";

void spell_push(SpellWalk *walk, uint32_t tag, uint32_t ref) {
    if (walk->used + spell_entry > jui_expr_walk_cap) {
        walk->fine = false;
        return;
    }
    walk->expr->walk[walk->used] = tag;
    walk->expr->walk[walk->used + 1] = ref;
    walk->used += spell_entry;
}

void spell_put(SpellWalk *walk, const uint8_t *bytes, uint32_t length) {
    walk->fine = walk->fine && scratch_put(walk->expr, bytes, length);
}

void spell_byte(SpellWalk *walk, uint8_t byte) {
    spell_put(walk, &byte, 1);
}

static void spell_escape(SpellWalk *walk, uint8_t byte) {
    bool short_form = byte >= '\b' && byte <= '\r' && byte != '\v';
    uint8_t coded[] = {'\\', 'u', '0', '0', spell_hex[byte >> spell_nibble_bits], spell_hex[byte & spell_nibble_mask]};
    uint8_t brief[] = {'\\', short_form ? spell_short[byte - '\b'] : byte};
    bool plain = byte >= ' ' && byte != '"' && byte != '\\';
    if (plain) {
        spell_byte(walk, byte);
    } else if (byte < ' ' && !short_form) {
        spell_put(walk, coded, sizeof coded);
    } else {
        spell_put(walk, brief, sizeof brief);
    }
}

__attribute__((minsize)) void spell_string(SpellWalk *walk, JuiBytes text) {
    spell_byte(walk, '"');
    for (uint32_t i = 0; i < text.length; i++) {
        spell_escape(walk, text.bytes[i]);
    }
    spell_byte(walk, '"');
}
