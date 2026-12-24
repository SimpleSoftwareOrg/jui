#include "core/regex/src/internal.h"

#include <string.h>

enum {
    code_bits = 4,
    code_mask = 15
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

void regex_emit(RegexMachine *machine, uint32_t word) {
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

void regex_insert_slot(RegexMachine *machine, uint32_t place) {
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

uint32_t regex_allocate(RegexMachine *machine, uint32_t words) {
    if (machine->used + words > regex_pool_words) {
        machine->overflow = true;
        return 0;
    }
    machine->used += words;
    return machine->used - words;
}

uint32_t regex_data_word(uint32_t top, uint32_t offset, bool sticky) {
    return regex_encode(regex_op_data, top | (offset << regex_offset_shift) | (sticky ? 1u << regex_sticky_shift : 0u));
}

static uint32_t copy_word(RegexMachine *machine, uint32_t word, uint32_t source, uint32_t width) {
    uint32_t operand = regex_operand(word);
    if (jumps(word) && operand >= source && operand <= source + width) {
        return regex_encode(regex_code(word), operand - source + machine->size);
    }
    if (regex_code(word) == regex_op_data) {
        uint32_t top = operand & regex_top_mask;
        return regex_data_word(top, regex_allocate(machine, top / regex_word_bits + 1), (operand >> regex_sticky_shift) != 0);
    }
    return word;
}

void regex_copy_block(RegexMachine *machine, uint32_t source, uint32_t width) {
    if (machine->size + width > regex_program_cap) {
        machine->overflow = true;
        return;
    }
    for (uint32_t i = 0; i < width; i++) {
        machine->program[machine->size + i] = copy_word(machine, machine->program[source + i], source, width);
    }
    machine->size += width;
}
