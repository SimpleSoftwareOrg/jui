#include "format.h"

enum {
    walk_member = 0,
    walk_node = 1,
    walk_key = 2,
    walk_missing = 3,
    walk_expanded = 4,
    walk_entry = 2
};

typedef struct {
    JuiExpr *expr;
    const JuiData *data;
    uint32_t used;
    bool full;
} Walk;

static void push_entry(Walk *walk, uint32_t tag, uint32_t ref) {
    if (walk->used + walk_entry > jui_expr_walk_cap) {
        walk->full = true;
        return;
    }
    walk->expr->walk[walk->used] = tag;
    walk->expr->walk[walk->used + 1] = ref;
    walk->used += walk_entry;
}

static void emit_text(Walk *walk, JuiBytes text) {
    records_program_text(&walk->expr->writer, records_op_string, text.bytes, text.length);
}

static void emit_scalar(Walk *walk, const JuiValue *value) {
    RecordsProgramWriter *writer = &walk->expr->writer;
    if (value->type == jui_type_bool) {
        records_program_emit(writer, value->flag ? records_op_true : records_op_false, 0, 0);
    } else if (value->type == jui_type_number) {
        records_program_number(writer, jui_number_to_double(value->number));
    } else if (value->type == jui_type_string) {
        emit_text(walk, value->text);
    } else {
        records_program_emit(writer, records_op_null, 0, 0);
    }
}

static void expand_member(Walk *walk, const JuiValue *value, uint32_t ref) {
    push_entry(walk, walk_member | walk_expanded, ref);
    for (uint32_t i = value->count; i > 0; i--) {
        push_entry(walk, walk_member, value->first + i - 1);
    }
}

static void visit_member(Walk *walk, uint32_t tag, uint32_t ref) {
    const JuiValue *value = &walk->expr->members[ref];
    bool composite = value->type == jui_type_list || value->type == jui_type_object;
    if (value->type == jui_type_node) {
        push_entry(walk, walk_node, value->node);
    } else if (!composite) {
        emit_scalar(walk, value);
    } else if (tag == walk_member) {
        expand_member(walk, value, ref);
    } else {
        uint32_t count = value->type == jui_type_object ? value->count / walk_entry : value->count;
        records_program_emit(&walk->expr->writer, value->type == jui_type_object ? records_op_object : records_op_list, count, 0);
    }
}

static void expand_node(Walk *walk, uint32_t node) {
    const JuiData *data = walk->data;
    bool object = jui_data_kind(data, node) == jui_kind_object;
    push_entry(walk, walk_node | walk_expanded, node);
    for (uint32_t i = jui_data_count(data, node); i > 0; i--) {
        uint32_t child = jui_data_item(data, node, i - 1);
        push_entry(walk, child == jui_data_none ? walk_missing : walk_node, child);
        if (object && child != jui_data_none) {
            push_entry(walk, walk_key, child);
        }
    }
}

static void visit_node(Walk *walk, uint32_t tag, uint32_t node) {
    JuiKind kind = jui_data_kind(walk->data, node);
    if (kind != jui_kind_object && kind != jui_kind_array) {
        JuiValue scalar;
        value_of_node(walk->data, node, &scalar);
        emit_scalar(walk, &scalar);
    } else if (tag == walk_node) {
        expand_node(walk, node);
    } else {
        records_program_emit(&walk->expr->writer, kind == jui_kind_object ? records_op_object : records_op_list,
                             jui_data_count(walk->data, node), 0);
    }
}

static void visit(Walk *walk, uint32_t tag, uint32_t ref) {
    uint32_t expanded = walk_expanded;
    uint32_t base = tag & ~expanded;
    if (base == walk_member) {
        visit_member(walk, tag, ref);
    } else if (base == walk_node) {
        visit_node(walk, tag, ref);
    } else if (base == walk_key) {
        emit_text(walk, jui_data_key(walk->data, ref));
    } else {
        records_program_emit(&walk->expr->writer, records_op_null, 0, 0);
    }
}

uint32_t jui_expr_constant_raw(JuiExpr *expr, const JuiData *data, const JuiValue *value, const JuiSpace *out) {
    Walk walk = {expr, data, 0, false};
    if (jui_expr_room(expr) == 0) {
        return 0;
    }
    expr->members[expr->member_used] = *value;
    records_program_reset(&expr->writer);
    push_entry(&walk, walk_member, expr->member_used);
    while (walk.used > 0 && !walk.full) {
        walk.used -= walk_entry;
        visit(&walk, expr->walk[walk.used], expr->walk[walk.used + 1]);
    }
    return walk.full ? 0 : records_program_finish(&expr->writer, out->bytes, out->capacity);
}
