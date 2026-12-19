#include <stddef.h>

#include "format.h"

enum {
    json_member = 0,
    json_node = 1,
    json_member_key = 2,
    json_node_key = 3,
    json_punct = 4,
    json_entry = 2,
    json_pair = 2,
    json_nibble_bits = 4,
    json_nibble_mask = 15
};

enum { json_mark_comma = 0, json_mark_list_end = 1, json_mark_object_end = 2, json_mark_null = 3 };

typedef struct {
    uint32_t tag;
    uint32_t ref;
    uint32_t count;
    bool object;
} JsonParent;

typedef struct {
    JuiExpr *expr;
    const JuiData *data;
    uint32_t used;
    bool fine;
} JsonWalk;

static const uint8_t json_null[] = "null";
static const uint8_t json_true[] = "true";
static const uint8_t json_false[] = "false";
static const uint8_t json_hex[] = "0123456789abcdef";
static const uint8_t json_short[] = "btnvfr";
static const uint8_t json_marks[] = ",]}";

static void json_push(JsonWalk *walk, uint32_t tag, uint32_t ref) {
    if (walk->used + json_entry > jui_expr_walk_cap) {
        walk->fine = false;
        return;
    }
    walk->expr->walk[walk->used] = tag;
    walk->expr->walk[walk->used + 1] = ref;
    walk->used += json_entry;
}

static void json_put(JsonWalk *walk, const uint8_t *bytes, uint32_t length) {
    walk->fine = walk->fine && scratch_put(walk->expr, bytes, length);
}

static void json_byte(JsonWalk *walk, uint8_t byte) {
    json_put(walk, &byte, 1);
}

static void json_escape(JsonWalk *walk, uint8_t byte) {
    bool short_form = byte >= '\b' && byte <= '\r' && byte != '\v';
    uint8_t coded[] = {'\\', 'u', '0', '0', json_hex[byte >> json_nibble_bits], json_hex[byte & json_nibble_mask]};
    uint8_t brief[] = {'\\', short_form ? json_short[byte - '\b'] : byte};
    bool plain = byte >= ' ' && byte != '"' && byte != '\\';
    if (plain) {
        json_byte(walk, byte);
    } else if (byte < ' ' && !short_form) {
        json_put(walk, coded, sizeof coded);
    } else {
        json_put(walk, brief, sizeof brief);
    }
}

static void json_string(JsonWalk *walk, JuiBytes text) {
    json_byte(walk, '"');
    for (uint32_t i = 0; i < text.length; i++) {
        json_escape(walk, text.bytes[i]);
    }
    json_byte(walk, '"');
}

static void json_scalar(JsonWalk *walk, JuiValue value) {
    JuiBytes text = {json_null, sizeof json_null - 1};
    if (value.type == jui_type_string) {
        json_string(walk, value.text);
        return;
    }
    if (value.type == jui_type_number) {
        walk->fine = walk->fine && jui_expr_text(walk->expr, value, &text) == jui_expr_ok;
        return;
    }
    if (value.type == jui_type_bool) {
        text.bytes = value.flag ? json_true : json_false;
        text.length = value.flag ? sizeof json_true - 1 : sizeof json_false - 1;
    }
    json_put(walk, text.bytes, text.length);
}

static uint32_t json_child(const JsonWalk *walk, const JsonParent *parent, uint32_t index) {
    if (parent->tag == json_node) {
        return jui_data_item(walk->data, parent->ref, index);
    }
    return walk->expr->members[parent->ref].first + index * (parent->object ? json_pair : 1);
}

static void json_push_child(JsonWalk *walk, const JsonParent *parent, uint32_t index) {
    uint32_t ref = json_child(walk, parent, index);
    bool member = parent->tag == json_member;
    if (!member && ref == jui_data_none) {
        json_push(walk, json_punct, json_mark_null);
    } else if (parent->object) {
        json_push(walk, parent->tag, member ? ref + 1 : ref);
        json_push(walk, member ? json_member_key : json_node_key, ref);
    } else {
        json_push(walk, parent->tag, ref);
    }
}

static void json_children(JsonWalk *walk, const JsonParent *parent) {
    json_byte(walk, parent->object ? '{' : '[');
    json_push(walk, json_punct, parent->object ? json_mark_object_end : json_mark_list_end);
    for (uint32_t i = parent->count; i > 0; i--) {
        json_push_child(walk, parent, i - 1);
        if (i > 1) {
            json_push(walk, json_punct, json_mark_comma);
        }
    }
}

static void json_visit_member(JsonWalk *walk, uint32_t ref) {
    JuiValue value = walk->expr->members[ref];
    if (value.type == jui_type_node) {
        json_push(walk, json_node, value.node);
    } else if (value.type == jui_type_list || value.type == jui_type_object) {
        bool object = value.type == jui_type_object;
        JsonParent parent = {json_member, ref, object ? value.count / json_pair : value.count, object};
        json_children(walk, &parent);
    } else {
        json_scalar(walk, value);
    }
}

static void json_visit_node(JsonWalk *walk, uint32_t node) {
    JuiKind kind = jui_data_kind(walk->data, node);
    if (kind == jui_kind_object || kind == jui_kind_array) {
        JsonParent parent = {json_node, node, jui_data_count(walk->data, node), kind == jui_kind_object};
        json_children(walk, &parent);
    } else {
        json_scalar(walk, value_of_node(walk->data, node));
    }
}

static void json_key(JsonWalk *walk, JuiBytes key) {
    json_string(walk, key);
    json_byte(walk, ':');
}

static void json_visit(JsonWalk *walk, uint32_t tag, uint32_t ref) {
    if (tag == json_member) {
        json_visit_member(walk, ref);
    } else if (tag == json_node) {
        json_visit_node(walk, ref);
    } else if (tag == json_member_key) {
        json_key(walk, walk->expr->members[ref].text);
    } else if (tag == json_node_key) {
        json_key(walk, jui_data_key(walk->data, ref));
    } else if (ref == json_mark_null) {
        json_put(walk, json_null, sizeof json_null - 1);
    } else {
        json_byte(walk, json_marks[ref]);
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

JuiExprStatus jui_expr_json(JuiExpr *expr, const JuiData *data, JuiValue value, JuiBytes *text) {
    JsonWalk walk = {expr, data, 0, expr->member_used < jui_expr_member_cap};
    uint32_t start = expr->scratch_used;
    if (walk.fine) {
        expr->members[expr->member_used] = value;
        json_push(&walk, json_member, expr->member_used);
    }
    while (walk.used > 0 && walk.fine) {
        walk.used -= json_entry;
        json_visit(&walk, expr->walk[walk.used], expr->walk[walk.used + 1]);
    }
    text->bytes = expr->scratch + start;
    text->length = expr->scratch_used - start;
    return walk.fine ? jui_expr_ok : jui_expr_full;
}
