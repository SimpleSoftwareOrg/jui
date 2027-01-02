#ifndef JUI_CORE_EVAL_EVAL_H
#define JUI_CORE_EVAL_EVAL_H

#include "core/expr/expr.h"
#include "core/regex/regex.h"

enum {
    jui_route_call_cap = 16,
    jui_route_program_bytes = 384,
    jui_route_value_bytes = 384,
    jui_route_error_cap = 8,
    jui_route_message_bytes = 160,
    jui_route_open_bytes = 2048,
    jui_route_id_bytes = 12,
    jui_route_all_local = 0xFFFF,
    jui_route_all_remote = 0xFFFF,
    jui_route_name_cap = 32,
    jui_route_depth_cap = 64,
    jui_route_walk_cap = 64,
    jui_route_word_bits = 32,
    jui_route_template_words = records_cap_program_ops / jui_route_word_bits
};

typedef struct {
    uint32_t count;
    uint32_t dropped;
    uint32_t slot[jui_route_name_cap];
    uint64_t key[jui_route_name_cap];
} JuiRouteNames;

typedef enum {
    jui_routed_value,
    jui_routed_waiting,
    jui_routed_failed,
    jui_routed_quiet
} JuiRoutedState;

typedef struct {
    uint32_t code;
    uint32_t surface;
    uint32_t ident_length;
    uint32_t message_length;
    uint8_t ident[jui_route_id_bytes];
    uint8_t message[jui_route_message_bytes];
} JuiRouteError;

typedef struct {
    uint64_t key;
    uint32_t surface;
    uint32_t scope;
    uint32_t state;
    uint32_t serial;
    uint32_t age;
    bool activated;
    uint32_t program_length;
    uint32_t value_length;
    uint8_t program[jui_route_program_bytes];
    uint8_t value[jui_route_value_bytes];
} JuiRouteEntry;

typedef struct {
    JuiRouteEntry entries[jui_route_call_cap];
    JuiRouteError errors[jui_route_error_cap];
    uint32_t error_used;
    uint32_t serial_next;
    uint32_t scope_next;
    uint32_t clock_now;
} JuiRouteBook;

typedef struct {
    uint8_t arguments[jui_route_program_bytes];
    uint64_t hashes[jui_route_depth_cap];
    uint32_t starts[jui_route_depth_cap];
    uint32_t template_map[jui_route_template_words];
    JuiValue decoded[jui_route_depth_cap];
    uint32_t walk_first[jui_route_walk_cap];
    uint32_t walk_count[jui_route_walk_cap];
} JuiRouteScratch;

typedef enum {
    jui_open_none = 0,
    jui_open_ready = 1,
    jui_open_refused = 2
} JuiOpenState;

typedef struct {
    uint32_t state;
    uint32_t url_length;
    uint8_t url[jui_route_open_bytes];
} JuiOpenUrl;

typedef struct {
    JuiRouteNames names;
    JuiRouteBook book;
    JuiRouteScratch scratch;
    JuiOpenUrl open;
    bool collect_open;
    bool mute_refusal;
} JuiRouting;

typedef struct {
    uint32_t surface;
    uint32_t catalog;
    uint32_t scope;
    bool activated;
    bool listener;
    bool fresh;
    const uint32_t *local;
    uint32_t remote;
    const JuiRouteNames *names;
    JuiRouting *routing;
} JuiRoute;

typedef struct {
    JuiRoutedState state;
    JuiExprStatus status;
    bool noted;
    bool unread;
} JuiRouted;

__attribute__((warn_unused_result)) JuiExprStatus jui_eval_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result);
__attribute__((warn_unused_result)) JuiExprStatus jui_eval_answer(JuiExpr *expr, const JuiData *data);
enum { jui_eval_no_regex = 0x40000000 };

void jui_eval_regex_set(const JuiRegexPart *part);
__attribute__((warn_unused_result)) bool jui_eval_regex_here(void);
__attribute__((warn_unused_result)) bool jui_eval_regex_missed(void);
__attribute__((warn_unused_result)) bool jui_eval_boolean_raw(const JuiExpr *expr, const JuiData *data, const JuiValue *value);
__attribute__((warn_unused_result)) JuiBytes jui_eval_reason(void);

__attribute__((warn_unused_result)) uint32_t jui_eval_function_bit_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) JuiRouted jui_eval_route_raw(JuiExpr *expr, const JuiExprInput *input, const JuiRoute *route,
                                                                 JuiValue *result);
__attribute__((warn_unused_result)) uint32_t jui_eval_route_scope(JuiRouting *routing);
void jui_eval_route_release(JuiRouting *routing, uint32_t scope);
__attribute__((warn_unused_result)) bool jui_eval_route_open(JuiRouting *routing, uint32_t scope);
__attribute__((warn_unused_result)) uint32_t jui_eval_route_send(JuiRouting *routing, RecordsWriter *writer, uint32_t cause);
__attribute__((warn_unused_result)) bool jui_eval_route_settle(JuiRouting *routing, const RecordsFunctionResult *result);
void jui_eval_route_cancel(JuiRouting *routing, uint32_t surface);
void jui_eval_route_touch(JuiRouting *routing, uint32_t surface);
void jui_eval_route_forget(JuiRouting *routing, uint32_t surface);
__attribute__((warn_unused_result)) bool jui_eval_route_error(JuiRouting *routing, JuiRouteError *error);
void jui_eval_route_reset(JuiRouting *routing);
__attribute__((warn_unused_result)) uint32_t jui_eval_route_open_state(const JuiRouting *routing);
__attribute__((warn_unused_result)) bool jui_eval_route_take_open(JuiRouting *routing, JuiBytes *url);
__attribute__((warn_unused_result)) bool jui_eval_route_valid(const JuiRouting *routing);
__attribute__((warn_unused_result)) bool jui_eval_names_has_raw(const JuiRouteNames *names, uint32_t slot, const uint8_t *bytes,
                                                                uint32_t length);
void jui_eval_names_add_raw(JuiRouteNames *names, uint32_t slot, const uint8_t *bytes, uint32_t length);
void jui_eval_names_drop(JuiRouteNames *names, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t jui_eval_rpc(JuiExpr *expr, const JuiData *data, const RecordsFunctionCall *call,
                                                          RecordsWriter *writer);

__attribute__((warn_unused_result)) static inline JuiExprStatus jui_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    return jui_eval_raw(expr, &input, result);
}

__attribute__((warn_unused_result)) static inline JuiRouted jui_eval_route(JuiExpr *expr, JuiExprInput input, const JuiRoute *route,
                                                                           JuiValue *result) {
    return jui_eval_route_raw(expr, &input, route, result);
}

__attribute__((warn_unused_result)) static inline bool jui_eval_boolean(const JuiExpr *expr, const JuiData *data, JuiValue value) {
    return jui_eval_boolean_raw(expr, data, &value);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_eval_function_bit(JuiBytes name) {
    return jui_eval_function_bit_raw(name.bytes, name.length);
}

__attribute__((warn_unused_result)) static inline bool jui_eval_names_has(const JuiRouteNames *names, uint32_t slot, JuiBytes name) {
    return jui_eval_names_has_raw(names, slot, name.bytes, name.length);
}

static inline void jui_eval_names_add(JuiRouteNames *names, uint32_t slot, JuiBytes name) {
    jui_eval_names_add_raw(names, slot, name.bytes, name.length);
}

#endif
