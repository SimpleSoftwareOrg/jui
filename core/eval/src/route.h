#ifndef JUI_CORE_EVAL_SRC_ROUTE_H
#define JUI_CORE_EVAL_SRC_ROUTE_H

#include "internal.h"

enum {
    route_none = 0,
    route_pending = 1,
    route_failed = 2
};

static const uint32_t route_any = UINT32_MAX;

typedef struct {
    uint32_t states;
    uint32_t surface;
    uint32_t scope;
    uint32_t serial;
    uint64_t key;
} RouteMatch;

__attribute__((warn_unused_result)) bool route_matches(const JuiRouteEntry *entry, const RouteMatch *match);
__attribute__((warn_unused_result)) JuiRouteEntry *route_pick(JuiRouteBook *book, const RouteMatch *match);
void route_sweep(JuiRouteBook *book, const RouteMatch *match, uint32_t next);
__attribute__((warn_unused_result)) JuiRouteError *route_keep_error_raw(JuiRouteBook *book, uint32_t surface, const uint8_t *bytes,
                                                                        uint32_t length);
__attribute__((warn_unused_result)) uint64_t route_mix_word(uint64_t hash, uint64_t word);
__attribute__((warn_unused_result)) uint64_t route_canonical_raw(JuiRouteScratch *scratch, const uint8_t *bytes, uint32_t length);
void route_map_templates_raw(JuiRouteScratch *scratch, const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool route_in_template(const JuiRouteScratch *scratch, uint32_t position);
void route_marker(uint32_t marker, JuiValue *value);
__attribute__((warn_unused_result)) uint32_t route_marker_in_raw(JuiRouteScratch *scratch, const JuiExpr *expr, const JuiValue *value);
__attribute__((warn_unused_result)) bool route_decode(JuiRouteScratch *scratch, JuiExpr *expr, JuiBytes program, JuiValue *value);
__attribute__((warn_unused_result)) JuiExprStatus route_remote(JuiExpr *expr, const JuiData *data, const JuiRoute *route);
__attribute__((warn_unused_result)) JuiExprStatus eval_start_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result);
__attribute__((warn_unused_result)) JuiExprStatus eval_explained(JuiExprStatus status);
__attribute__((warn_unused_result)) JuiExprStatus eval_local(JuiExpr *expr, const JuiData *data, EvalFunction function,
                                                             const JuiRoute *route);
__attribute__((warn_unused_result)) EvalFunction eval_function_of_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) JuiExprStatus eval_dispatch(const EvalCall *call, EvalFunction function, JuiValue *result);
void eval_note_clear(void);
void eval_note_reset_raw(const char *text, const uint8_t *bytes, uint32_t length);

__attribute__((warn_unused_result)) static inline uint32_t eval_place_of(EvalFunction function) {
    return function > eval_not ? eval_add : function;
}

__attribute__((warn_unused_result)) static inline JuiRouteError *route_keep_error(JuiRouteBook *book, uint32_t surface, JuiBytes message) {
    return route_keep_error_raw(book, surface, message.bytes, message.length);
}

__attribute__((warn_unused_result)) static inline uint64_t route_canonical(JuiRouteScratch *scratch, JuiBytes program) {
    return route_canonical_raw(scratch, program.bytes, program.length);
}

static inline void route_map_templates(JuiRouteScratch *scratch, JuiBytes program) {
    route_map_templates_raw(scratch, program.bytes, program.length);
}

__attribute__((warn_unused_result)) static inline uint32_t route_marker_in(JuiRouteScratch *scratch, const JuiExpr *expr, JuiValue value) {
    return route_marker_in_raw(scratch, expr, &value);
}

__attribute__((warn_unused_result)) static inline JuiExprStatus eval_start(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    return eval_start_raw(expr, &input, result);
}

__attribute__((warn_unused_result)) static inline EvalFunction eval_function_of(JuiBytes name) {
    return eval_function_of_raw(name.bytes, name.length);
}

static inline void eval_note_reset(const char *text, JuiBytes detail) {
    eval_note_reset_raw(text, detail.bytes, detail.length);
}

#endif
