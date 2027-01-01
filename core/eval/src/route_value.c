#include <string.h>

#include "route.h"
#include "rt/conv.h"

static const uint64_t hash_basis = 1469598103934665603u;
static const uint64_t hash_prime = 1099511628211u;
static const uint32_t fold_shift = 29;

enum {
    walk_cap = jui_route_walk_cap,
    depth_cap = jui_route_depth_cap,
    word_bits = jui_route_word_bits,
    pair_width = 2
};

__attribute__((noinline)) uint64_t route_mix_word(uint64_t hash, uint64_t word) {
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

__attribute__((noinline)) static uint64_t combine(const uint64_t *hashes, uint32_t code, uint32_t pops, uint32_t top) {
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

__attribute__((minsize)) uint64_t route_canonical_raw(JuiRouteScratch *scratch, const uint8_t *bytes, uint32_t length) {
    JuiBytes program = {bytes, length};
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t used = 0;
    for (uint32_t i = 0; records_program_op(bytes, length, i, &instruction); i++) {
        uint32_t pops = conv_at_most_u32(records_op_pops(&instruction));
        if (pops > used || instruction.code >= records_op_count || used - pops >= depth_cap) {
            return jui_bytes_mix_raw(hash_basis, bytes, length);
        }
        used -= pops;
        JuiBytes part = op_bytes(program, &instruction);
        uint64_t scalar = jui_bytes_mix_raw(route_mix_word(hash_basis, instruction.code), part.bytes, part.length);
        scratch->hashes[used] = pops > 0 || instruction.code == records_op_list || instruction.code == records_op_object
                                     ? combine(scratch->hashes, instruction.code, pops, used)
                                     : scalar;
        used++;
    }
    return used == 1 ? scratch->hashes[0] : jui_bytes_mix_raw(hash_basis, bytes, length);
}

static void mark_range(uint32_t *template_map, uint32_t first, uint32_t end) {
    for (uint32_t i = first; i < end && i < records_cap_program_ops; i++) {
        template_map[i / word_bits] |= 1u << (i % word_bits);
    }
}

void route_map_templates_raw(JuiRouteScratch *scratch, const uint8_t *bytes, uint32_t length) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t used = 0;
    memset(scratch->template_map, 0, sizeof scratch->template_map);
    for (uint32_t i = 0; records_program_op(bytes, length, i, &instruction) && i < records_cap_program_ops; i++) {
        uint32_t pops = instruction.code < records_op_count ? conv_at_most_u32(records_op_pops(&instruction)) : used + 1;
        if (pops > used || used - pops >= depth_cap) {
            return;
        }
        uint32_t start = pops > 0 ? scratch->starts[used - pops] : i;
        if (instruction.code == records_op_concat) {
            mark_range(scratch->template_map, start, i);
        }
        used -= pops;
        scratch->starts[used] = start;
        used++;
    }
}

bool route_in_template(const JuiRouteScratch *scratch, uint32_t position) {
    return position < records_cap_program_ops && (scratch->template_map[position / word_bits] >> (position % word_bits) & 1u) != 0;
}

void route_marker(uint32_t marker, JuiValue *value) {
    eval_blank(jui_type_absent, value);
    value->first = conv_low_u16(marker);
}

static uint32_t marker_of(const JuiValue *value) {
    bool marked = value->type == jui_type_absent && value->first <= route_failed;
    return marked ? value->first : route_none;
}

static uint32_t worse(uint32_t found, uint32_t marker) {
    return marker > found ? marker : found;
}

static bool nested(const JuiValue *value) {
    return (value->type == jui_type_list || value->type == jui_type_object) && value->count > 0;
}

static uint32_t scan_members(JuiRouteScratch *scratch, const JuiExpr *expr, uint32_t *used) {
    uint32_t first = scratch->walk_first[*used];
    uint32_t count = scratch->walk_count[*used];
    uint32_t found = route_none;
    for (uint32_t i = first; i < first + count && i < jui_expr_member_cap; i++) {
        const JuiValue *member = &expr->members[i];
        found = worse(found, marker_of(member));
        if (nested(member) && *used < walk_cap) {
            scratch->walk_first[*used] = member->first;
            scratch->walk_count[*used] = member->count;
            *used += 1;
        }
    }
    return found;
}

uint32_t route_marker_in_raw(JuiRouteScratch *scratch, const JuiExpr *expr, const JuiValue *value) {
    uint32_t found = marker_of(value);
    uint32_t used = nested(value) ? 1 : 0;
    scratch->walk_first[0] = value->first;
    scratch->walk_count[0] = value->count;
    while (used > 0 && found != route_failed) {
        used--;
        found = worse(found, scan_members(scratch, expr, &used));
    }
    return found;
}

static void scalar_value(JuiBytes program, const RecordsOp *instruction, JuiValue *value) {
    eval_blank(jui_type_null, value);
    double number = 0;
    if (instruction->code == records_op_true || instruction->code == records_op_false) {
        eval_flag(instruction->code == records_op_true, value);
    } else if (instruction->code == records_op_string) {
        value->type = jui_type_string;
        value->text = op_bytes(program, instruction);
    } else if (instruction->code == records_op_number) {
        memcpy(&number, program.bytes + instruction->offset, sizeof number);
        value->type = jui_number_from_double(number, &value->number) ? jui_type_number : jui_type_null;
    }
}

static bool gather(JuiValue *decoded, JuiExpr *expr, uint32_t *used, const RecordsOp *instruction) {
    uint32_t code = instruction->code;
    uint32_t pops = conv_at_most_u32(records_op_pops(instruction));
    if (pops > *used || pops > jui_expr_room(expr)) {
        return false;
    }
    *used -= pops;
    JuiValue *target = &decoded[*used];
    if (pops > 0) {
        memcpy(&expr->members[expr->member_used], target, pops * sizeof decoded[0]);
    }
    eval_blank(code == records_op_list ? jui_type_list : jui_type_object, target);
    target->first = conv_low_u16(expr->member_used);
    target->count = conv_at_most_u16(pops);
    expr->member_used += pops;
    *used += 1;
    return true;
}

typedef struct {
    JuiValue *decoded;
    JuiExpr *expr;
    uint32_t used;
} Decoder;

static bool decode_op(Decoder *decoder, JuiBytes program, const RecordsOp *instruction) {
    bool compound = instruction->code == records_op_list || instruction->code == records_op_object;
    if (compound) {
        return gather(decoder->decoded, decoder->expr, &decoder->used, instruction);
    }
    if (decoder->used >= depth_cap) {
        return false;
    }
    scalar_value(program, instruction, &decoder->decoded[decoder->used]);
    decoder->used += 1;
    return true;
}

__attribute__((minsize)) bool route_decode(JuiRouteScratch *scratch, JuiExpr *expr, JuiBytes program, JuiValue *value) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    Decoder decoder = {scratch->decoded, expr, 0};
    bool fits = true;
    for (uint32_t i = 0; fits && records_program_op(program.bytes, program.length, i, &instruction); i++) {
        fits = decode_op(&decoder, program, &instruction);
    }
    if (decoder.used == 1 && fits) {
        *value = scratch->decoded[0];
    } else {
        eval_blank(jui_type_null, value);
    }
    return decoder.used == 1 && fits;
}
