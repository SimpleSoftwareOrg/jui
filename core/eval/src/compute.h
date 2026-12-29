#ifndef JUI_CORE_EVAL_SRC_COMPUTE_H
#define JUI_CORE_EVAL_SRC_COMPUTE_H

#include "internal.h"

enum {
    compute_unknown = 0,
    compute_less = 1,
    compute_same = 2,
    compute_more = 4,
    compute_apart = 8
};

bool compute_aligned(JuiNumber *left, JuiNumber *right);
bool compute_amount(const JuiValue *value, JuiNumber *number);
bool compute_added(JuiNumber *total, JuiNumber other);
uint32_t compute_order(const JuiValue *left, const JuiValue *right, bool same_only);
void compute_compare(const EvalCall *call, EvalFunction function, JuiValue *result);
void compute_list(const EvalCall *call, EvalFunction function, JuiValue *result);

#endif
