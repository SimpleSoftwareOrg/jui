#include "core/regex/src/internal.h"

#include <string.h>

typedef struct {
    uint32_t minimum;
    uint32_t maximum;
    bool unbounded;
    bool possible;
} RegexRepeat;

enum {
    code_bits = 4,
    code_mask = 15,
    chain_none = 0xFFFF,
    chain_mask = 0xFFFF,
    pool_shift = 16
};

uint32_t regex_encode(uint32_t code, uint32_t operand) {
    return code | (operand << code_bits);
}

uint32_t regex_code(uint32_t word) {
    return word & code_mask;
}

uint32_t regex_operand(uint32_t word) {
    return word >> code_bits;
}

static void emit(RegexMachine *machine, uint32_t word) {
    if (machine->size >= regex_program_cap) {
        machine->overflow = true;
        return;
    }
    machine->program[machine->size] = word;
    machine->size++;
}

static bool jumps(uint32_t word) {
    return regex_code(word) == regex_op_split || regex_code(word) == regex_op_jump;
}

static bool behind(uint32_t word, uint32_t place) {
    return jumps(word) && regex_operand(word) >= place;
}

static void insert_slot(RegexMachine *machine, uint32_t place) {
    if (machine->size >= regex_program_cap) {
        machine->overflow = true;
        return;
    }
    uint32_t *program = machine->program;
    memmove(program + place + 1, program + place, (machine->size - place) * sizeof *program);
    machine->size++;
    for (uint32_t i = place + 1; i < machine->size; i++) {
        if (behind(program[i], place)) {
            program[i] = regex_encode(regex_code(program[i]), regex_operand(program[i]) + 1);
        }
    }
}

static uint32_t allocate(RegexMachine *machine, uint32_t words) {
    if (machine->used + words > regex_pool_words) {
        machine->overflow = true;
        return 0;
    }
    machine->used += words;
    return machine->used - words;
}

static uint32_t data_word(uint32_t top, uint32_t offset, bool sticky) {
    return regex_encode(regex_op_data, top | (offset << regex_offset_shift) | (sticky ? 1u << regex_sticky_shift : 0u));
}

static uint32_t copy_word(RegexMachine *machine, uint32_t word, uint32_t source, uint32_t width) {
    uint32_t operand = regex_operand(word);
    if (jumps(word) && operand >= source && operand <= source + width) {
        return regex_encode(regex_code(word), operand - source + machine->size);
    }
    if (regex_code(word) == regex_op_data) {
        uint32_t top = operand & regex_top_mask;
        return data_word(top, allocate(machine, top / regex_word_bits + 1), (operand >> regex_sticky_shift) != 0);
    }
    return word;
}

static void copy_block(RegexMachine *machine, uint32_t source, uint32_t width) {
    if (machine->size + width > regex_program_cap) {
        machine->overflow = true;
        return;
    }
    for (uint32_t i = 0; i < width; i++) {
        machine->program[machine->size + i] = copy_word(machine, machine->program[source + i], source, width);
    }
    machine->size += width;
}

static void copy_blocks(RegexMachine *machine, uint32_t source, uint32_t width, uint32_t times) {
    for (uint32_t i = 0; i < times && !machine->overflow; i++) {
        copy_block(machine, source, width);
    }
}

static void copy_optional(RegexMachine *machine, uint32_t source, uint32_t width, uint32_t times) {
    uint32_t end = machine->size + times * (width + 1);
    for (uint32_t i = 0; i < times && !machine->overflow; i++) {
        emit(machine, regex_encode(regex_op_split, end));
        copy_block(machine, source, width);
    }
}

static RegexRepeat clamp(const RegexSpace *space, uint32_t head) {
    const RegexToken *token = &space->tokens[head];
    uint32_t length = regex_body_length(space, head);
    uint32_t limit = space->machine.length;
    RegexRepeat repeat = {token->minimum, token->maximum, regex_unbounded(token), true};
    if (length == 0) {
        repeat.minimum = repeat.minimum < limit + 1 ? repeat.minimum : limit + 1;
        repeat.maximum = repeat.maximum < limit + 1 ? repeat.maximum : limit + 1;
        return repeat;
    }
    repeat.possible = (uint64_t)repeat.minimum * length <= limit;
    repeat.maximum = repeat.maximum < limit / length ? repeat.maximum : limit / length;
    return repeat;
}

static void expand_loop(RegexMachine *machine, uint32_t start, uint32_t width, uint32_t minimum) {
    if (minimum > 0) {
        copy_blocks(machine, start, width, minimum - 1);
        emit(machine, regex_encode(regex_op_split, machine->size - width));
        return;
    }
    emit(machine, regex_encode(regex_op_jump, start));
    if (!machine->overflow) {
        machine->program[start] = regex_encode(regex_op_split, machine->size);
    }
}

static void expand_range(RegexMachine *machine, uint32_t start, uint32_t width, RegexRepeat repeat) {
    uint32_t optional = repeat.maximum - repeat.minimum;
    if ((uint64_t)repeat.minimum * width + (uint64_t)optional * (width + 1) > regex_program_cap) {
        machine->overflow = true;
        return;
    }
    if (repeat.minimum > 0) {
        copy_blocks(machine, start, width, repeat.minimum - 1);
        copy_optional(machine, start, width, optional);
        return;
    }
    if (!machine->overflow) {
        machine->program[start] = regex_encode(regex_op_split, start + optional * (width + 1));
        copy_optional(machine, start + 1, width, optional - 1);
    }
}

static void drop_block(RegexMachine *machine, uint32_t start, uint32_t pool_top, bool possible) {
    machine->size = start;
    machine->used = pool_top;
    if (!possible) {
        emit(machine, regex_encode(regex_op_fail, 0));
    }
}

static void repeat_block(RegexMachine *machine, uint32_t start, RegexRepeat repeat) {
    uint32_t width = machine->size - start;
    if (repeat.minimum == 0) {
        insert_slot(machine, start);
    }
    if (repeat.unbounded) {
        expand_loop(machine, start, width, repeat.minimum);
    } else {
        expand_range(machine, start, width, repeat);
    }
}

static void apply_quantifier(RegexSpace *space, uint32_t head, uint32_t start, uint32_t pool_top) {
    if (!regex_quantified(&space->tokens[head])) {
        return;
    }
    RegexRepeat repeat = clamp(space, head);
    if (!repeat.possible || (!repeat.unbounded && repeat.maximum == 0)) {
        drop_block(&space->machine, start, pool_top, repeat.possible);
    } else {
        repeat_block(&space->machine, start, repeat);
    }
}

static bool counted(const RegexToken *token) {
    if (!regex_quantified(token)) {
        return false;
    }
    return regex_unbounded(token) ? token->minimum > 1 : token->maximum > 1;
}

static void emit_counter(RegexSpace *space, uint32_t index) {
    RegexMachine *machine = &space->machine;
    RegexRepeat repeat = clamp(space, index);
    if (!repeat.possible) {
        emit(machine, regex_encode(regex_op_fail, 0));
        return;
    }
    uint32_t top = repeat.unbounded ? repeat.minimum : repeat.maximum;
    uint32_t offset = allocate(machine, top / regex_word_bits + 1);
    emit(machine, regex_encode(regex_op_count, index | (repeat.minimum << regex_minimum_shift)));
    emit(machine, data_word(top, offset, repeat.unbounded));
}

static void compile_charset(RegexSpace *space, uint32_t index) {
    RegexMachine *machine = &space->machine;
    if (counted(&space->tokens[index])) {
        emit_counter(space, index);
        return;
    }
    uint32_t start = machine->size;
    emit(machine, regex_encode(regex_op_char, index));
    if (!machine->overflow) {
        apply_quantifier(space, index, start, machine->used);
    }
}

static uint32_t enter_group(RegexSpace *space, uint32_t index) {
    RegexMachine *machine = &space->machine;
    RegexToken *close = &space->tokens[index];
    const RegexToken *open = &space->tokens[close->link];
    if (index != machine->base && regex_lookahead(open)) {
        RegexOp code = (open->value & regex_byte_mask) == regex_group_ahead ? regex_op_ahead : regex_op_ahead_not;
        emit(machine, regex_encode(code, open->minimum));
        return (uint32_t)close->link - 1;
    }
    machine->stack[machine->depth] = index & regex_half_mask;
    machine->depth++;
    close->minimum = machine->size & regex_half_mask;
    close->maximum = machine->size & regex_half_mask;
    close->value = chain_none | (machine->used << pool_shift);
    return index - 1;
}

static void next_branch(RegexSpace *space) {
    RegexMachine *machine = &space->machine;
    RegexToken *close = &space->tokens[machine->stack[machine->depth - 1]];
    uint32_t start = close->maximum;
    insert_slot(machine, start);
    emit(machine, regex_encode(regex_op_jump, close->value & chain_mask));
    if (machine->overflow) {
        return;
    }
    machine->program[start] = regex_encode(regex_op_split, machine->size);
    close->value = (close->value & ~(uint32_t)chain_mask) | (machine->size - 1);
    close->maximum = machine->size & regex_half_mask;
}

static void patch(RegexMachine *machine, uint32_t head) {
    uint32_t place = head;
    for (uint32_t i = 0; i < regex_program_cap && place != chain_none; i++) {
        uint32_t next = regex_operand(machine->program[place]);
        machine->program[place] = regex_encode(regex_op_jump, machine->size);
        place = next;
    }
}

static uint32_t leave_group(RegexSpace *space, uint32_t index, uint32_t open) {
    RegexMachine *machine = &space->machine;
    machine->depth--;
    const RegexToken *close = &space->tokens[machine->stack[machine->depth]];
    patch(machine, close->value & chain_mask);
    if (index == open) {
        return regex_none;
    }
    apply_quantifier(space, index, close->minimum, close->value >> pool_shift);
    return index - 1;
}

static uint32_t compile_token(RegexSpace *space, uint32_t index, uint32_t open) {
    const RegexToken *token = &space->tokens[index];
    if (token->kind == regex_kind_close) {
        return enter_group(space, index);
    }
    if (token->kind == regex_kind_open) {
        return leave_group(space, index, open);
    }
    if (token->kind == regex_kind_bar) {
        next_branch(space);
    } else if (token->kind == regex_kind_anchor) {
        emit(&space->machine, regex_encode(regex_op_assert, token->value));
    } else {
        compile_charset(space, index);
    }
    return index - 1;
}

static void compile_automaton(RegexSpace *space, uint32_t open, uint32_t close) {
    RegexMachine *machine = &space->machine;
    uint32_t identity = machine->automata;
    if (identity >= regex_automaton_cap) {
        machine->overflow = true;
        return;
    }
    space->tokens[open].minimum = identity & regex_half_mask;
    machine->base = close;
    machine->depth = 0;
    uint32_t index = close;
    for (uint32_t i = 0; i < regex_token_cap && index != regex_none && !machine->overflow; i++) {
        index = compile_token(space, index, open);
    }
    emit(machine, regex_encode(regex_op_accept, identity));
    machine->limits[identity] = machine->size & regex_half_mask;
    machine->automata++;
}

bool regex_compile(RegexSpace *space, uint32_t length) {
    RegexMachine *machine = &space->machine;
    machine->size = 0;
    machine->used = 0;
    machine->length = length;
    machine->automata = 0;
    machine->overflow = false;
    for (uint32_t i = 0; i < space->count && !machine->overflow; i++) {
        const RegexToken *token = &space->tokens[i];
        if (token->kind == regex_kind_close && regex_lookahead(&space->tokens[token->link])) {
            compile_automaton(space, token->link, i);
        }
    }
    if (!machine->overflow) {
        compile_automaton(space, 0, space->count - 1);
    }
    return !machine->overflow;
}
