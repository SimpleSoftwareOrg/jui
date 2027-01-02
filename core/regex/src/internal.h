#ifndef JUI_CORE_REGEX_SRC_INTERNAL_H
#define JUI_CORE_REGEX_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "core/regex/regex.h"

enum {
    regex_pattern_cap = 256,
    regex_value_cap = 4096,
    regex_bound_cap = 65535,
    regex_point_cap = 0x10FFFF,
    regex_token_cap = regex_pattern_cap + 2,
    regex_set_words = (regex_token_cap + 63) / 64,
    regex_program_cap = 1024,
    regex_program_words = regex_program_cap / 64,
    regex_pool_words = 192,
    regex_ahead_cap = regex_pattern_cap / 4,
    regex_automaton_cap = regex_ahead_cap + 1,
    regex_length_cap = 8192,
    regex_unlinked = 0xFFFF,
    regex_token_mask = 0x1FF,
    regex_minimum_shift = 9,
    regex_top_mask = 0x1FFF,
    regex_offset_shift = 13,
    regex_offset_mask = 0xFF,
    regex_sticky_shift = 21,
    regex_byte_mask = 0xFF,
    regex_half_mask = 0xFFFF,
    regex_word_bits = 64,
    regex_tail_mask = 0xC0,
    regex_tail_mark = 0x80,
    regex_tail_bits = 6,
    regex_tail_value = 0x3F,
    regex_flag_words = 2,
    regex_counter_words = 2,
    regex_surrogate_low = 0xD800,
    regex_surrogate_high = 0xDFFF,
    regex_code_bits = 4,
    regex_code_mask = 15
};

static const uint32_t regex_none = UINT32_MAX;

typedef enum {
    regex_kind_point,
    regex_kind_class,
    regex_kind_escape,
    regex_kind_anchor,
    regex_kind_open,
    regex_kind_close,
    regex_kind_bar
} RegexKind;

enum {
    regex_flag_quantified = 1,
    regex_flag_unbounded = 2,
    regex_flag_negated = 4
};

typedef enum {
    regex_group_capture,
    regex_group_plain,
    regex_group_ahead,
    regex_group_ahead_not
} RegexGroup;

typedef enum {
    regex_anchor_start,
    regex_anchor_end,
    regex_anchor_boundary,
    regex_anchor_inside
} RegexAnchor;

typedef enum {
    regex_table_digit,
    regex_table_word,
    regex_table_space,
    regex_table_line
} RegexTable;

typedef enum {
    regex_form_range,
    regex_form_table,
    regex_form_anchor
} RegexForm;

typedef enum {
    regex_op_char,
    regex_op_split,
    regex_op_jump,
    regex_op_assert,
    regex_op_ahead,
    regex_op_ahead_not,
    regex_op_accept,
    regex_op_fail,
    regex_op_count,
    regex_op_data
} RegexOp;

typedef struct {
    uint32_t value;
    uint16_t link;
    uint16_t minimum;
    uint16_t maximum;
    uint8_t kind;
    uint8_t flags;
} RegexToken;

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
    uint32_t offset;
    bool failed;
} RegexScanner;

typedef struct {
    uint32_t low;
    uint32_t high;
    uint8_t form;
    uint8_t table;
    bool negated;
} RegexItem;

typedef struct {
    uint64_t left[regex_set_words];
    uint64_t right[regex_set_words];
    uint64_t pending[regex_set_words];
} RegexAnalysis;

typedef struct {
    uint32_t program[regex_program_cap];
    uint64_t sets[2][regex_program_words];
    uint16_t stack[regex_program_cap];
    uint64_t pool[regex_pool_words];
    uint16_t limits[regex_automaton_cap];
    uint64_t accepted[regex_flag_words];
    uint64_t known[regex_set_words];
    uint64_t hits[regex_set_words];
    uint32_t size;
    uint32_t used;
    uint32_t length;
    uint32_t automata;
    uint32_t depth;
    uint32_t base;
    uint32_t flip;
    bool overflow;
} RegexMachine;

typedef struct {
    JuiBytes pattern;
    uint32_t count;
    RegexToken tokens[regex_token_cap];
    RegexAnalysis analysis;
    RegexMachine machine;
} RegexSpace;

typedef struct {
    RegexSpace *space;
    RegexScanner scanner;
} RegexParser;

typedef struct {
    uint16_t low;
    uint16_t high;
} RegexRange;

__attribute__((warn_unused_result)) bool regex_utf8_valid(JuiBytes text);
__attribute__((warn_unused_result)) uint32_t regex_decode(const uint8_t *bytes, uint32_t length, uint32_t offset, uint32_t *width);
__attribute__((warn_unused_result)) uint32_t regex_peek(const RegexScanner *scanner);
__attribute__((warn_unused_result)) uint32_t regex_peek_second(const RegexScanner *scanner);
__attribute__((warn_unused_result)) uint32_t regex_next(RegexScanner *scanner);
void regex_skip(RegexScanner *scanner);
__attribute__((warn_unused_result)) uint32_t regex_letter(const uint8_t *letters, uint32_t point);
__attribute__((warn_unused_result)) bool regex_eat(RegexScanner *scanner, uint32_t point);
__attribute__((warn_unused_result)) uint32_t regex_next_hex(RegexScanner *scanner);

__attribute__((warn_unused_result)) bool regex_read_escape(RegexScanner *scanner, bool in_class, RegexItem *item);
__attribute__((warn_unused_result)) bool regex_read_item(RegexScanner *scanner, RegexItem *item);
__attribute__((warn_unused_result)) bool regex_member(const RegexSpace *space, uint32_t index, uint32_t point);
__attribute__((warn_unused_result)) RegexScanner regex_class_scanner(const RegexSpace *space, const RegexToken *token);
__attribute__((warn_unused_result)) bool regex_both(const RegexSpace *space, uint32_t left, uint32_t right, uint32_t point);
__attribute__((warn_unused_result)) bool regex_meet(const RegexSpace *space, uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) const RegexRange *regex_table_ranges(uint32_t table, uint32_t *count);
__attribute__((warn_unused_result)) bool regex_table_has(uint32_t table, uint32_t point);
__attribute__((warn_unused_result)) bool regex_word(uint32_t point);

static inline void regex_fail(RegexParser *parser) {
    parser->scanner.failed = true;
}

void regex_add_token(RegexParser *parser, uint32_t kind, uint32_t value, uint32_t flags);
__attribute__((warn_unused_result)) bool regex_parse(RegexSpace *space, JuiBytes pattern);

__attribute__((warn_unused_result)) static inline uint32_t regex_term_end(const RegexSpace *space, uint32_t index) {
    const RegexToken *token = &space->tokens[index];
    return token->kind == regex_kind_open ? token->link + 1u : index + 1;
}

__attribute__((warn_unused_result)) static inline bool regex_ends_alternative(const RegexSpace *space, uint32_t index) {
    uint8_t kind = space->tokens[index].kind;
    return kind == regex_kind_bar || kind == regex_kind_close;
}

__attribute__((warn_unused_result)) uint32_t regex_next_alternative(const RegexSpace *space, uint32_t start);

__attribute__((warn_unused_result)) static inline bool regex_charset(const RegexToken *token) {
    return token->kind == regex_kind_point || token->kind == regex_kind_class || token->kind == regex_kind_escape;
}

__attribute__((warn_unused_result)) bool regex_lookahead(const RegexToken *token);

__attribute__((warn_unused_result)) static inline bool regex_quantified(const RegexToken *token) {
    return (token->flags & regex_flag_quantified) != 0;
}

__attribute__((warn_unused_result)) static inline bool regex_unbounded(const RegexToken *token) {
    return (token->flags & regex_flag_unbounded) != 0;
}

__attribute__((warn_unused_result)) bool regex_vanishes(const RegexToken *token);
__attribute__((warn_unused_result)) uint32_t regex_body_length(const RegexSpace *space, uint32_t index);
__attribute__((warn_unused_result)) uint32_t regex_term_length(const RegexSpace *space, uint32_t index);
void regex_measure(RegexSpace *space);

__attribute__((warn_unused_result)) JuiRegexVerdict regex_check(RegexSpace *space);

__attribute__((warn_unused_result)) static inline uint32_t regex_encode(uint32_t code, uint32_t operand) {
    return code | (operand << regex_code_bits);
}

__attribute__((warn_unused_result)) static inline uint32_t regex_code(uint32_t word) {
    return word & regex_code_mask;
}

__attribute__((warn_unused_result)) static inline uint32_t regex_operand(uint32_t word) {
    return word >> regex_code_bits;
}
void regex_emit(RegexMachine *machine, uint32_t word);
void regex_insert_slot(RegexMachine *machine, uint32_t place);
__attribute__((warn_unused_result)) uint32_t regex_allocate(RegexMachine *machine, uint32_t words);
__attribute__((warn_unused_result)) uint32_t regex_data_word(uint32_t top, uint32_t offset, bool sticky);
void regex_copy_block(RegexMachine *machine, uint32_t source, uint32_t width);
__attribute__((warn_unused_result)) bool regex_compile(RegexSpace *space, uint32_t length);

__attribute__((warn_unused_result)) bool regex_run(RegexSpace *space, JuiBytes value, uint32_t length);

#endif
