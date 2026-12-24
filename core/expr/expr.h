#ifndef JUI_CORE_EXPR_EXPR_H
#define JUI_CORE_EXPR_EXPR_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "records/records.h"

enum {
    jui_expr_member_cap = records_cap_program_ops + 32,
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
    JuiType type;
    bool flag;
    JuiNumber number;
    JuiBytes text;
    uint32_t node;
    uint32_t first;
    uint32_t count;
} JuiValue;

typedef struct {
    const uint8_t *program;
    uint32_t first;
    uint32_t count;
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
} JuiNumberStyle;

typedef struct {
    JuiBytes program;
    const JuiData *data;
    uint32_t context;
    uint32_t index;
} JuiExprInput;

static const uint32_t jui_expr_no_item = UINT32_MAX;

uint32_t jui_expr_room(const JuiExpr *expr);
JuiExprStatus jui_expr_start(JuiExpr *expr, JuiExprInput input);
JuiExprStatus jui_expr_resume(JuiExpr *expr, JuiExprInput input, JuiValue *result);
void jui_expr_keep(JuiExpr *expr, JuiBytes program, JuiValue list);
uint32_t jui_expr_flat_count(JuiBytes program);
bool jui_expr_flat_item(JuiExpr *expr, const JuiExprInput *input, uint32_t index, JuiValue *item);
bool jui_expr_kept(JuiExpr *expr, JuiBytes program, JuiValue *list);
bool jui_expr_forget(JuiExpr *expr);
JuiExprStatus jui_expr_answer(JuiExpr *expr, JuiValue value);
JuiExprStatus jui_expr_text(JuiExpr *expr, JuiValue value, JuiBytes *text);
JuiExprStatus jui_expr_stringify(JuiExpr *expr, const JuiData *data, JuiValue value, JuiBytes *text);
bool jui_expr_composite(const JuiData *data, JuiValue value);
JuiExprStatus jui_expr_format(JuiExpr *expr, JuiNumber number, JuiNumberStyle style, JuiBytes *text);
int32_t jui_expr_integer(JuiValue value);
int64_t jui_expr_whole(JuiValue value);
bool jui_expr_held(JuiValue value, int64_t most);
bool jui_expr_truthy(JuiValue value);
bool jui_expr_next_path(JuiBytes program, uint32_t *position, JuiBytes *path);
int32_t jui_expr_scaled(JuiValue value, uint32_t factor);
uint32_t jui_expr_length(const JuiData *data, JuiValue list);
JuiValue jui_expr_item(const JuiExpr *expr, const JuiData *data, JuiValue list, uint32_t index);
JuiValue jui_expr_at(const JuiData *data, uint32_t node);
JuiValue jui_expr_key(const JuiExpr *expr, const JuiData *data, JuiValue object, JuiBytes key);
uint32_t jui_expr_constant(JuiExpr *expr, const JuiData *data, JuiValue value, JuiSpace out);

#endif
