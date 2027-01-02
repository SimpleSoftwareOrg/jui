#ifndef JUI_CORE_EXPR_EXPR_H
#define JUI_CORE_EXPR_EXPR_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "records/records.h"

enum {
    jui_expr_member_cap = records_program_values + 32,
    jui_expr_scratch_bytes = 4096,
    jui_expr_walk_cap = 2048,
    jui_expr_kept_cap = 8
};

typedef enum {
    jui_expr_ok,
    jui_expr_invalid,
    jui_expr_type_error,
    jui_expr_unknown_function,
    jui_expr_full,
    jui_expr_call,
    jui_expr_no_template
} JuiExprStatus;

typedef enum {
    jui_type_absent,
    jui_type_null,
    jui_type_bool,
    jui_type_number,
    jui_type_string,
    jui_type_node,
    jui_type_list,
    jui_type_object,
    jui_type_component
} JuiType;

typedef struct {
    JuiNumber number;
    JuiBytes text;
    uint32_t node;
    uint16_t first;
    uint16_t count;
    JuiType type;
    bool flag;
} JuiValue;

_Static_assert(jui_expr_member_cap <= UINT16_MAX, "a value names its members in 16 bits");

typedef struct {
    const uint8_t *program;
    uint16_t first;
    uint16_t count;
} JuiKeptList;

typedef struct {
    JuiValue members[jui_expr_member_cap];
    uint8_t scratch[jui_expr_scratch_bytes];
    uint32_t stack_used;
    uint32_t member_used;
    uint32_t scratch_used;
    uint32_t walk[jui_expr_walk_cap];
    RecordsProgramWriter writer;
    bool capture;
    JuiBytes called;
    uint32_t called_catalog;
    uint32_t called_function;
    JuiValue arguments;
    uint32_t position;
    JuiKeptList kept[jui_expr_kept_cap];
    uint32_t kept_used;
    uint32_t kept_members;
} JuiExpr;

typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
} JuiSpace;

typedef struct {
    uint32_t decimals;
    bool grouping;
    bool trim;
    bool typeset;
} JuiNumberStyle;

typedef struct {
    JuiBytes program;
    const JuiData *data;
    uint32_t context;
    uint32_t index;
} JuiExprInput;

static const uint32_t jui_expr_no_item = UINT32_MAX;

__attribute__((warn_unused_result)) uint32_t jui_expr_room(const JuiExpr *expr);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_start_raw(JuiExpr *expr, const JuiExprInput *input);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_resume_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result);
void jui_expr_keep_raw(JuiExpr *expr, const uint8_t *program, uint32_t length, const JuiValue *list);
__attribute__((warn_unused_result)) uint32_t jui_expr_flat_count_raw(const uint8_t *program, uint32_t length);
__attribute__((warn_unused_result)) bool jui_expr_flat_item(JuiExpr *expr, const JuiExprInput *input, uint32_t index, JuiValue *item);
__attribute__((warn_unused_result)) bool jui_expr_kept_raw(JuiExpr *expr, const uint8_t *program, JuiValue *list);
__attribute__((warn_unused_result)) bool jui_expr_forget(JuiExpr *expr);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_answer_raw(JuiExpr *expr, const JuiValue *value);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_text_raw(JuiExpr *expr, const JuiValue *value, JuiBytes *text);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_stringify_raw(JuiExpr *expr, const JuiData *data, const JuiValue *value,
                                                                         JuiBytes *text);
__attribute__((warn_unused_result)) bool jui_expr_composite_raw(const JuiData *data, const JuiValue *value);
__attribute__((warn_unused_result)) bool jui_expr_raised(int64_t *mantissa, uint32_t steps);
__attribute__((warn_unused_result)) JuiExprStatus jui_expr_format(JuiExpr *expr, JuiNumber number, JuiNumberStyle style, JuiBytes *text);
__attribute__((warn_unused_result)) int32_t jui_expr_integer_raw(const JuiValue *value);
__attribute__((warn_unused_result)) int64_t jui_expr_whole_raw(const JuiValue *value);
__attribute__((warn_unused_result)) bool jui_expr_held_raw(const JuiValue *value, int64_t most);
__attribute__((warn_unused_result)) bool jui_expr_truthy_raw(const JuiValue *value);
__attribute__((warn_unused_result)) bool jui_expr_next_path_raw(const uint8_t *program, uint32_t length, uint32_t *position,
                                                                JuiBytes *path);
__attribute__((warn_unused_result)) int32_t jui_expr_scaled_raw(const JuiValue *value, uint32_t factor);
__attribute__((warn_unused_result)) uint32_t jui_expr_length_raw(const JuiData *data, const JuiValue *list);
typedef struct {
    const JuiExpr *expr;
    const JuiData *data;
} JuiExprStore;

void jui_expr_item_raw(const JuiExprStore *store, const JuiValue *list, uint32_t index, JuiValue *item);
void jui_expr_at(const JuiData *data, uint32_t node, JuiValue *value);
void jui_expr_key_raw(const JuiExprStore *store, const JuiValue *object, const JuiBytes *key, JuiValue *value);
__attribute__((warn_unused_result)) uint32_t jui_expr_constant_raw(JuiExpr *expr, const JuiData *data, const JuiValue *value,
                                                                   const JuiSpace *out);

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_expr_start(JuiExpr *expr, JuiExprInput input) {
    return jui_expr_start_raw(expr, &input);
}

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_expr_resume(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    return jui_expr_resume_raw(expr, &input, result);
}

static inline void jui_expr_keep(JuiExpr *expr, JuiBytes program, JuiValue list) {
    jui_expr_keep_raw(expr, program.bytes, program.length, &list);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_expr_flat_count(JuiBytes program) {
    return jui_expr_flat_count_raw(program.bytes, program.length);
}

__attribute__((warn_unused_result)) static inline bool jui_expr_kept(JuiExpr *expr, JuiBytes program, JuiValue *list) {
    return jui_expr_kept_raw(expr, program.bytes, list);
}

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_expr_answer(JuiExpr *expr, JuiValue value) {
    return jui_expr_answer_raw(expr, &value);
}

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_expr_text(JuiExpr *expr, JuiValue value, JuiBytes *text) {
    return jui_expr_text_raw(expr, &value, text);
}

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_expr_stringify(JuiExpr *expr, const JuiData *data, JuiValue value,
                                                                                   JuiBytes *text) {
    return jui_expr_stringify_raw(expr, data, &value, text);
}

__attribute__((warn_unused_result)) static inline bool jui_expr_composite(const JuiData *data, JuiValue value) {
    return jui_expr_composite_raw(data, &value);
}

__attribute__((warn_unused_result)) static inline int32_t jui_expr_integer(JuiValue value) {
    return jui_expr_integer_raw(&value);
}

__attribute__((warn_unused_result)) static inline int64_t jui_expr_whole(JuiValue value) {
    return jui_expr_whole_raw(&value);
}

__attribute__((warn_unused_result)) static inline bool jui_expr_held(JuiValue value, int64_t most) {
    return jui_expr_held_raw(&value, most);
}

__attribute__((warn_unused_result)) static inline bool jui_expr_truthy(JuiValue value) {
    return jui_expr_truthy_raw(&value);
}

__attribute__((warn_unused_result)) static inline bool jui_expr_next_path(JuiBytes program, uint32_t *position, JuiBytes *path) {
    return jui_expr_next_path_raw(program.bytes, program.length, position, path);
}

__attribute__((warn_unused_result)) static inline int32_t jui_expr_scaled(JuiValue value, uint32_t factor) {
    return jui_expr_scaled_raw(&value, factor);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_expr_length(const JuiData *data, JuiValue list) {
    return jui_expr_length_raw(data, &list);
}

__attribute__((warn_unused_result)) static inline JuiValue jui_expr_item(const JuiExpr *expr, const JuiData *data, JuiValue list,
                                                                         uint32_t index) {
    JuiValue item;
    JuiExprStore store = {expr, data};
    jui_expr_item_raw(&store, &list, index, &item);
    return item;
}

__attribute__((warn_unused_result)) static inline JuiValue jui_expr_key(const JuiExpr *expr, const JuiData *data, JuiValue object,
                                                                        JuiBytes key) {
    JuiValue value;
    JuiExprStore store = {expr, data};
    jui_expr_key_raw(&store, &object, &key, &value);
    return value;
}

__attribute__((warn_unused_result)) static inline uint32_t jui_expr_constant(JuiExpr *expr, const JuiData *data, JuiValue value,
                                                                             JuiSpace out) {
    return jui_expr_constant_raw(expr, data, &value, &out);
}

__attribute__((warn_unused_result)) static inline JuiBytes jui_span_bytes(const RecordsHeader *header, RecordsSpan span) {
    return (JuiBytes){(const uint8_t *)header + span.offset, span.length};
}

#endif
