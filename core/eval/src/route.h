#ifndef JUI_CORE_EVAL_SRC_ROUTE_H
#define JUI_CORE_EVAL_SRC_ROUTE_H

#include "internal.h"

enum {
    route_none = 0,
    route_pending = 1,
    route_failed = 2
};

uint64_t route_mix(uint64_t hash, const uint8_t *bytes, uint32_t length);
uint64_t route_mix_word(uint64_t hash, uint64_t word);
uint64_t route_canonical(JuiRouteScratch *scratch, JuiBytes program);
void route_map_templates(JuiRouteScratch *scratch, JuiBytes program);
bool route_in_template(const JuiRouteScratch *scratch, uint32_t position);
JuiValue route_marker(uint32_t marker);
uint32_t route_marker_in(JuiRouteScratch *scratch, const JuiExpr *expr, JuiValue value);
bool route_decode(JuiRouteScratch *scratch, JuiExpr *expr, JuiBytes program, JuiValue *value);
JuiExprStatus route_remote(JuiExpr *expr, const JuiData *data, const JuiRoute *route);
JuiExprStatus eval_start(JuiExpr *expr, JuiExprInput input, JuiValue *result);
JuiExprStatus eval_explained(JuiExprStatus status);
JuiExprStatus eval_local(JuiExpr *expr, const JuiData *data, EvalFunction function, const JuiRoute *route);
EvalFunction eval_function_of(JuiBytes name);
void eval_note_reset(const char *text, JuiBytes detail);

#endif
