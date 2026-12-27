#include "core/regex/src/internal.h"

typedef struct {
    const uint8_t *bytes;
    uint32_t offset;
    uint32_t before;
    uint32_t position;
    uint32_t length;
    uint32_t point;
    uint32_t previous;
} RegexCursor;

enum {
    continuation_cap = 3,
    word_last = 63
};

static bool bit_has(const uint64_t *bits, uint32_t index) {
    return (bits[index / regex_word_bits] >> (index % regex_word_bits) & 1) != 0;
}

static void bit_add(uint64_t *bits, uint32_t index) {
    bits[index / regex_word_bits] |= (uint64_t)1 << (index % regex_word_bits);
}

static void bits_clear(uint64_t *bits, uint32_t words) {
    for (uint32_t i = 0; i < words; i++) {
        bits[i] = 0;
    }
}

static uint64_t *current_set(RegexMachine *machine) {
    return machine->sets[machine->flip];
}

static uint64_t *next_set(RegexMachine *machine) {
    return machine->sets[machine->flip ^ 1];
}

static uint32_t register_top(const RegexMachine *machine, uint32_t address) {
    return regex_operand(machine->program[address + 1]) & regex_top_mask;
}

static uint64_t *register_bits(RegexMachine *machine, uint32_t address) {
    uint32_t data = regex_operand(machine->program[address + 1]);
    return machine->pool + ((data >> regex_offset_shift) & regex_offset_mask);
}

static uint32_t counter_minimum(const RegexMachine *machine, uint32_t address) {
    return regex_operand(machine->program[address]) >> regex_minimum_shift;
}

static uint32_t counter_token(const RegexMachine *machine, uint32_t address) {
    return regex_operand(machine->program[address]) & regex_token_mask;
}

static void shift_register(RegexMachine *machine, uint32_t address, bool hit) {
    uint64_t *bits = register_bits(machine, address);
    uint32_t top = register_top(machine, address);
    uint32_t words = top / regex_word_bits + 1;
    bool keep = hit && ((regex_operand(machine->program[address + 1]) >> regex_sticky_shift) & 1) != 0 && bit_has(bits, top);
    for (uint32_t i = words; i > 0; i--) {
        uint32_t index = i - 1;
        uint64_t carry = index > 0 ? bits[index - 1] >> word_last : 0;
        bits[index] = hit ? (bits[index] << 1) | carry : 0;
    }
    if (top % regex_word_bits != word_last) {
        bits[words - 1] &= ((uint64_t)1 << (top % regex_word_bits + 1)) - 1;
    }
    if (keep) {
        bit_add(bits, top);
    }
}

static bool register_live(RegexMachine *machine, uint32_t address) {
    const uint64_t *bits = register_bits(machine, address);
    uint32_t words = register_top(machine, address) / regex_word_bits + 1;
    for (uint32_t i = 0; i < words; i++) {
        if (bits[i] != 0) {
            return true;
        }
    }
    return false;
}

static bool register_ready(RegexMachine *machine, uint32_t address) {
    const uint64_t *bits = register_bits(machine, address);
    uint32_t minimum = counter_minimum(machine, address);
    uint32_t words = register_top(machine, address) / regex_word_bits + 1;
    for (uint32_t i = minimum / regex_word_bits; i < words; i++) {
        uint64_t mask = i == minimum / regex_word_bits ? ~(uint64_t)0 << (minimum % regex_word_bits) : ~(uint64_t)0;
        if ((bits[i] & mask) != 0) {
            return true;
        }
    }
    return false;
}

static void enter(RegexMachine *machine, uint32_t address, uint32_t *depth) {
    if (regex_code(machine->program[address]) == regex_op_count) {
        bit_add(register_bits(machine, address), 0);
    }
    uint64_t *next = next_set(machine);
    if (bit_has(next, address) || *depth >= regex_program_cap) {
        return;
    }
    bit_add(next, address);
    machine->stack[*depth] = address & regex_half_mask;
    (*depth)++;
}

static bool holds(const RegexCursor *cursor, uint32_t anchor) {
    if (anchor == regex_anchor_start) {
        return cursor->position == 0;
    }
    if (anchor == regex_anchor_end) {
        return cursor->position == cursor->length;
    }
    bool boundary = regex_word(cursor->previous) != regex_word(cursor->point);
    return anchor == regex_anchor_boundary ? boundary : !boundary;
}

static bool passes(RegexMachine *machine, const RegexCursor *cursor, uint32_t address) {
    uint32_t word = machine->program[address];
    uint32_t code = regex_code(word);
    if (code == regex_op_assert) {
        return holds(cursor, regex_operand(word));
    }
    if (code == regex_op_count) {
        return counter_minimum(machine, address) == 0;
    }
    if (code != regex_op_ahead && code != regex_op_ahead_not) {
        return false;
    }
    return bit_has(machine->accepted, regex_operand(word)) == (code == regex_op_ahead);
}

static void expand(RegexMachine *machine, const RegexCursor *cursor, uint32_t address, uint32_t *depth) {
    uint32_t word = machine->program[address];
    uint32_t code = regex_code(word);
    bool jumps = code == regex_op_split || code == regex_op_jump;
    if (code == regex_op_accept) {
        bit_add(machine->accepted, regex_operand(word));
        return;
    }
    if (code == regex_op_split || (!jumps && passes(machine, cursor, address))) {
        enter(machine, address + (code == regex_op_count ? regex_counter_words : 1u), depth);
    }
    if (jumps) {
        enter(machine, regex_operand(word), depth);
    }
}

__attribute__((minsize)) static void follow(RegexMachine *machine, const RegexCursor *cursor, uint32_t address) {
    uint32_t depth = 0;
    enter(machine, address, &depth);
    for (uint32_t i = 0; i < regex_program_cap && depth > 0; i++) {
        depth--;
        expand(machine, cursor, machine->stack[depth], &depth);
    }
}

static bool cached_hit(const RegexSpace *space, RegexMachine *machine, uint32_t token, uint32_t point) {
    if (!bit_has(machine->known, token)) {
        bit_add(machine->known, token);
        if (regex_member(space, token, point)) {
            bit_add(machine->hits, token);
        }
    }
    return bit_has(machine->hits, token);
}

static uint32_t automaton_start(const RegexMachine *machine, uint32_t automaton) {
    return automaton == 0 ? 0 : machine->limits[automaton - 1];
}

static void shift_counters(const RegexSpace *space, RegexMachine *machine, const RegexCursor *cursor, uint32_t automaton) {
    const uint64_t *current = current_set(machine);
    for (uint32_t i = automaton_start(machine, automaton); i < machine->limits[automaton]; i++) {
        if (!bit_has(current, i) || regex_code(machine->program[i]) != regex_op_count) {
            continue;
        }
        shift_register(machine, i, cached_hit(space, machine, counter_token(machine, i), cursor->point));
        if (register_live(machine, i)) {
            bit_add(next_set(machine), i);
        }
    }
}

static void advance(const RegexSpace *space, RegexMachine *machine, const RegexCursor *cursor, uint32_t address) {
    uint32_t word = machine->program[address];
    if (regex_code(word) == regex_op_char && cached_hit(space, machine, regex_operand(word), cursor->point)) {
        follow(machine, cursor, address + 1);
    } else if (regex_code(word) == regex_op_count && register_ready(machine, address)) {
        follow(machine, cursor, address + regex_counter_words);
    }
}

static void step(const RegexSpace *space, RegexMachine *machine, const RegexCursor *cursor, uint32_t automaton) {
    shift_counters(space, machine, cursor, automaton);
    const uint64_t *current = current_set(machine);
    for (uint32_t i = automaton_start(machine, automaton); i < machine->limits[automaton]; i++) {
        if (bit_has(current, i)) {
            advance(space, machine, cursor, i);
        }
    }
}

static bool visit(RegexSpace *space, const RegexCursor *cursor, bool consume) {
    RegexMachine *machine = &space->machine;
    bits_clear(next_set(machine), regex_program_words);
    bits_clear(machine->accepted, regex_flag_words);
    bits_clear(machine->known, regex_set_words);
    bits_clear(machine->hits, regex_set_words);
    for (uint32_t i = 0; i < machine->automata; i++) {
        if (consume) {
            step(space, machine, cursor, i);
        }
        follow(machine, cursor, automaton_start(machine, i));
    }
    machine->flip ^= 1;
    return bit_has(machine->accepted, machine->automata - 1);
}

static uint32_t decode_before(const RegexCursor *cursor, uint32_t end, uint32_t *start) {
    uint32_t place = end - 1;
    for (uint32_t i = 0; i < continuation_cap && place > 0 && (cursor->bytes[place] & regex_tail_mask) == regex_tail_mark; i++) {
        place--;
    }
    uint32_t width = 0;
    *start = place;
    return regex_decode(cursor->bytes, end, place, &width);
}

static void retreat(RegexCursor *cursor) {
    cursor->point = cursor->previous;
    cursor->offset = cursor->before;
    cursor->position--;
    cursor->previous = regex_none;
    if (cursor->position > 0) {
        cursor->previous = decode_before(cursor, cursor->offset, &cursor->before);
    }
}

__attribute__((minsize)) bool regex_run(RegexSpace *space, JuiBytes value, uint32_t length) {
    if (!regex_compile(space, length)) {
        return false;
    }
    RegexMachine *machine = &space->machine;
    bits_clear(machine->sets[0], regex_program_words);
    bits_clear(machine->sets[1], regex_program_words);
    bits_clear(machine->pool, regex_pool_words);
    machine->flip = 0;
    RegexCursor cursor = {value.bytes, value.length, value.length, length, length, regex_none, regex_none};
    if (length > 0) {
        cursor.previous = decode_before(&cursor, cursor.offset, &cursor.before);
    }
    bool found = visit(space, &cursor, false);
    for (uint32_t i = 0; i < length && !found; i++) {
        retreat(&cursor);
        found = visit(space, &cursor, true);
    }
    return found;
}
