#include <string.h>

#include "route.h"

static const uint64_t hash_basis = 1469598103934665603u;
static const uint64_t hash_prime = 1099511628211u;
static const uint32_t fold_shift = 29;

enum {
    pair_width = 2,
    walk_cap = 64,
    depth_cap = 64,
    word_bits = 32,
    template_words = records_cap_program_ops / word_bits
};

static uint64_t hashes[depth_cap];
static uint32_t starts[depth_cap];
static uint32_t template_map[template_words];
static JuiValue decoded[depth_cap];
static uint32_t walk_first[walk_cap];
static uint32_t walk_count[walk_cap];

uint64_t route_mix(uint64_t hash, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        hash = (hash ^ bytes[i]) * hash_prime;
    }
    return hash;
}

uint64_t route_mix_word(uint64_t hash, uint64_t word) {
    hash = (hash ^ word) * hash_prime;
    return hash ^ hash >> fold_shift;
}

static JuiBytes op_bytes(JuiBytes program, const RecordsOp *instruction) {
    JuiBytes bytes = {program.bytes + instruction->offset, instruction->length};
    if (instruction->code == records_op_number) {
        bytes.length = sizeof(double);
    }
    bool pooled = instruction->code == records_op_number || instruction->code == records_op_string;
    bytes.length = pooled ? bytes.length : 0;
    return bytes;
}

static uint64_t combine(uint32_t code, uint32_t pops, uint32_t top) {
    uint64_t hash = route_mix_word(hash_basis, code);
    uint64_t pairs = 0;
    for (uint32_t i = 0; i < pops; i++) {
        hash = code == records_op_list ? route_mix_word(hash, hashes[top + i]) : hash;
    }
    for (uint32_t i = 0; code == records_op_object && i + 1 < pops; i += pair_width) {
        pairs += route_mix_word(route_mix_word(hash_basis, hashes[top + i]), hashes[top + i + 1]);
    }
    return route_mix_word(route_mix_word(hash, pops), pairs);
}

static uint32_t pops_of(const RecordsOp *instruction) {
    const RecordsOpShape *shape = &records_op_shapes[instruction->code];
    if (shape->pops_kind == records_pops_count) {
        return instruction->count;
    }
    return shape->pops_kind == records_pops_pairs ? instruction->count * pair_width : shape->pops;
}

uint64_t route_canonical(JuiBytes program) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t used = 0;
    for (uint32_t i = 0; records_program_op(program.bytes, program.length, i, &instruction); i++) {
        uint32_t pops = pops_of(&instruction);
        if (pops > used || instruction.code >= records_op_count || used - pops >= depth_cap) {
            return route_mix(hash_basis, program.bytes, program.length);
        }
        used -= pops;
        JuiBytes bytes = op_bytes(program, &instruction);
        uint64_t scalar = route_mix(route_mix_word(hash_basis, instruction.code), bytes.bytes, bytes.length);
        hashes[used] = pops > 0 || instruction.code == records_op_list || instruction.code == records_op_object
                           ? combine(instruction.code, pops, used)
                           : scalar;
        used++;
    }
    return used == 1 ? hashes[0] : route_mix(hash_basis, program.bytes, program.length);
}

static void mark_range(uint32_t first, uint32_t end) {
    for (uint32_t i = first; i < end && i < records_cap_program_ops; i++) {
        template_map[i / word_bits] |= 1u << (i % word_bits);
    }
}

void route_map_templates(JuiBytes program) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t used = 0;
    memset(template_map, 0, sizeof template_map);
    for (uint32_t i = 0; records_program_op(program.bytes, program.length, i, &instruction) && i < records_cap_program_ops; i++) {
        uint32_t pops = instruction.code < records_op_count ? pops_of(&instruction) : used + 1;
        if (pops > used || used - pops >= depth_cap) {
            return;
        }
        uint32_t start = pops > 0 ? starts[used - pops] : i;
        if (instruction.code == records_op_concat) {
            mark_range(start, i);
        }
        used -= pops;
        starts[used] = start;
        used++;
    }
}

bool route_in_template(uint32_t position) {
    return position < records_cap_program_ops && (template_map[position / word_bits] >> (position % word_bits) & 1u) != 0;
}

JuiValue route_marker(uint32_t marker) {
    JuiValue value = eval_blank(jui_type_absent);
    value.first = marker;
    return value;
}

static uint32_t marker_of(JuiValue value) {
    bool marked = value.type == jui_type_absent && value.first <= route_failed;
    return marked ? value.first : route_none;
}

static uint32_t worse(uint32_t found, uint32_t marker) {
    return marker > found ? marker : found;
}

static bool nested(JuiValue value) {
    return (value.type == jui_type_list || value.type == jui_type_object) && value.count > 0;
}

static uint32_t scan_members(const JuiExpr *expr, uint32_t first, uint32_t count, uint32_t *used) {
    uint32_t found = route_none;
    for (uint32_t i = first; i < first + count && i < jui_expr_member_cap; i++) {
        JuiValue member = expr->members[i];
        found = worse(found, marker_of(member));
        if (nested(member) && *used < walk_cap) {
            walk_first[*used] = member.first;
            walk_count[*used] = member.count;
            *used += 1;
        }
    }
    return found;
}

uint32_t route_marker_in(const JuiExpr *expr, JuiValue value) {
    uint32_t found = marker_of(value);
    uint32_t used = nested(value) ? 1 : 0;
    walk_first[0] = value.first;
    walk_count[0] = value.count;
    while (used > 0 && found != route_failed) {
        used--;
        found = worse(found, scan_members(expr, walk_first[used], walk_count[used], &used));
    }
    return found;
}

static JuiValue scalar_value(JuiBytes program, const RecordsOp *instruction) {
    JuiValue value = eval_blank(jui_type_null);
    double number = 0;
    if (instruction->code == records_op_true || instruction->code == records_op_false) {
        value = eval_flag(instruction->code == records_op_true);
    } else if (instruction->code == records_op_string) {
        value.type = jui_type_string;
        value.text = op_bytes(program, instruction);
    } else if (instruction->code == records_op_number) {
        memcpy(&number, program.bytes + instruction->offset, sizeof number);
        value.type = jui_number_from_double(number, &value.number) ? jui_type_number : jui_type_null;
    }
    return value;
}

static bool gather(JuiExpr *expr, uint32_t *used, uint32_t code, uint32_t pops) {
    if (pops > *used || pops > jui_expr_member_cap - expr->member_used) {
        return false;
    }
    *used -= pops;
    JuiValue value = eval_blank(code == records_op_list ? jui_type_list : jui_type_object);
    value.first = expr->member_used;
    value.count = pops;
    if (pops > 0) {
        memcpy(&expr->members[expr->member_used], &decoded[*used], pops * sizeof decoded[0]);
    }
    expr->member_used += pops;
    decoded[*used] = value;
    *used += 1;
    return true;
}

bool route_decode(JuiExpr *expr, JuiBytes program, JuiValue *value) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t used = 0;
    bool fits = true;
    for (uint32_t i = 0; fits && records_program_op(program.bytes, program.length, i, &instruction); i++) {
        bool compound = instruction.code == records_op_list || instruction.code == records_op_object;
        if (compound) {
            fits = gather(expr, &used, instruction.code, pops_of(&instruction));
        } else {
            fits = used < depth_cap;
            decoded[used < depth_cap ? used : 0] = scalar_value(program, &instruction);
            used += fits ? 1 : 0;
        }
    }
    *value = used == 1 && fits ? decoded[0] : eval_blank(jui_type_null);
    return used == 1 && fits;
}
