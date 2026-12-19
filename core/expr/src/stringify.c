#include <stddef.h>

#include "format.h"

enum {
    spell_member = 0,
    spell_node = 1,
    spell_member_key = 2,
    spell_node_key = 3,
    spell_punct = 4,
    spell_entry = 2,
    spell_pair = 2,
    spell_nibble_bits = 4,
    spell_nibble_mask = 15
};

enum { spell_mark_comma = 0, spell_mark_list_end = 1, spell_mark_object_end = 2, spell_mark_null = 3 };

typedef struct {
    uint32_t tag;
    uint32_t ref;
    uint32_t count;
    bool object;
} SpellParent;

typedef struct {
    JuiExpr *expr;
    const JuiData *data;
    uint32_t used;
    bool fine;
} SpellWalk;

static const uint8_t spell_null[] = "null";
static const uint8_t spell_true[] = "true";
static const uint8_t spell_false[] = "false";
static const uint8_t spell_hex[] = "0123456789abcdef";
static const uint8_t spell_short[] = "btnvfr";
static const uint8_t spell_marks[] = ",]}";

static void spell_push(SpellWalk *walk, uint32_t tag, uint32_t ref) {
    if (walk->used + spell_entry > jui_expr_walk_cap) {
        walk->fine = false;
        return;
    }
    walk->expr->walk[walk->used] = tag;
    walk->expr->walk[walk->used + 1] = ref;
    walk->used += spell_entry;
}

static void spell_put(SpellWalk *walk, const uint8_t *bytes, uint32_t length) {
    walk->fine = walk->fine && scratch_put(walk->expr, bytes, length);
}

static void spell_byte(SpellWalk *walk, uint8_t byte) {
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

static void spell_string(SpellWalk *walk, JuiBytes text) {
    spell_byte(walk, '"');
    for (uint32_t i = 0; i < text.length; i++) {
        spell_escape(walk, text.bytes[i]);
    }
    spell_byte(walk, '"');
}

static void spell_scalar(SpellWalk *walk, JuiValue value) {
    JuiBytes text = {spell_null, sizeof spell_null - 1};
    if (value.type == jui_type_string) {
        spell_string(walk, value.text);
        return;
    }
    if (value.type == jui_type_number) {
        walk->fine = walk->fine && jui_expr_text(walk->expr, value, &text) == jui_expr_ok;
        return;
    }
    if (value.type == jui_type_bool) {
        text.bytes = value.flag ? spell_true : spell_false;
        text.length = value.flag ? sizeof spell_true - 1 : sizeof spell_false - 1;
    }
    spell_put(walk, text.bytes, text.length);
}

static uint32_t spell_child(const SpellWalk *walk, const SpellParent *parent, uint32_t index) {
    if (parent->tag == spell_node) {
        return jui_data_item(walk->data, parent->ref, index);
    }
    return walk->expr->members[parent->ref].first + index * (parent->object ? spell_pair : 1);
}

static void spell_push_child(SpellWalk *walk, const SpellParent *parent, uint32_t index) {
    uint32_t ref = spell_child(walk, parent, index);
    bool member = parent->tag == spell_member;
    if (!member && ref == jui_data_none) {
        spell_push(walk, spell_punct, spell_mark_null);
    } else if (parent->object) {
        spell_push(walk, parent->tag, member ? ref + 1 : ref);
        spell_push(walk, member ? spell_member_key : spell_node_key, ref);
    } else {
        spell_push(walk, parent->tag, ref);
    }
}

static void spell_children(SpellWalk *walk, const SpellParent *parent) {
    spell_byte(walk, parent->object ? '{' : '[');
    spell_push(walk, spell_punct, parent->object ? spell_mark_object_end : spell_mark_list_end);
    for (uint32_t i = parent->count; i > 0; i--) {
        spell_push_child(walk, parent, i - 1);
        if (i > 1) {
            spell_push(walk, spell_punct, spell_mark_comma);
        }
    }
}

static void spell_visit_member(SpellWalk *walk, uint32_t ref) {
    JuiValue value = walk->expr->members[ref];
    if (value.type == jui_type_node) {
        spell_push(walk, spell_node, value.node);
    } else if (value.type == jui_type_list || value.type == jui_type_object) {
        bool object = value.type == jui_type_object;
        SpellParent parent = {spell_member, ref, object ? value.count / spell_pair : value.count, object};
        spell_children(walk, &parent);
    } else {
        spell_scalar(walk, value);
    }
}

static void spell_visit_node(SpellWalk *walk, uint32_t node) {
    JuiKind kind = jui_data_kind(walk->data, node);
    if (kind == jui_kind_object || kind == jui_kind_array) {
        SpellParent parent = {spell_node, node, jui_data_count(walk->data, node), kind == jui_kind_object};
        spell_children(walk, &parent);
    } else {
        spell_scalar(walk, value_of_node(walk->data, node));
    }
}

static void spell_key(SpellWalk *walk, JuiBytes key) {
    spell_string(walk, key);
    spell_byte(walk, ':');
}

static void spell_visit(SpellWalk *walk, uint32_t tag, uint32_t ref) {
    if (tag == spell_member) {
        spell_visit_member(walk, ref);
    } else if (tag == spell_node) {
        spell_visit_node(walk, ref);
    } else if (tag == spell_member_key) {
        spell_key(walk, walk->expr->members[ref].text);
    } else if (tag == spell_node_key) {
        spell_key(walk, jui_data_key(walk->data, ref));
    } else if (ref == spell_mark_null) {
        spell_put(walk, spell_null, sizeof spell_null - 1);
    } else {
        spell_byte(walk, spell_marks[ref]);
    }
}

bool jui_expr_composite(const JuiData *data, JuiValue value) {
    if (data == NULL) {
        return false;
    }
    JuiKind kind = value.type == jui_type_node ? jui_data_kind(data, value.node) : jui_kind_absent;
    bool node = kind == jui_kind_object || kind == jui_kind_array;
    return node || value.type == jui_type_list || value.type == jui_type_object;
}

JuiExprStatus jui_expr_stringify(JuiExpr *expr, const JuiData *data, JuiValue value, JuiBytes *text) {
    SpellWalk walk = {expr, data, 0, expr->member_used < jui_expr_member_cap};
    uint32_t start = expr->scratch_used;
    if (walk.fine) {
        expr->members[expr->member_used] = value;
        spell_push(&walk, spell_member, expr->member_used);
    }
    while (walk.used > 0 && walk.fine) {
        walk.used -= spell_entry;
        spell_visit(&walk, expr->walk[walk.used], expr->walk[walk.used + 1]);
    }
    text->bytes = expr->scratch + start;
    text->length = expr->scratch_used - start;
    return walk.fine ? jui_expr_ok : jui_expr_full;
}
