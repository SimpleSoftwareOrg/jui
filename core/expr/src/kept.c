#include "format.h"

bool jui_expr_forget(JuiExpr *expr) {
    bool any = expr->kept_used > 0;
    expr->kept_used = 0;
    expr->kept_members = 0;
    return any;
}

void jui_expr_keep_raw(JuiExpr *expr, const uint8_t *bytes, uint32_t length, const JuiValue *list) {
    bool room = list->type == jui_type_list && expr->kept_used < jui_expr_kept_cap;
    if (room && records_program_check(bytes, length, true)) {
        expr->kept[expr->kept_used] = (JuiKeptList){bytes, list->first, list->count};
        expr->kept_used++;
        expr->kept_members = expr->member_used;
    }
}

bool jui_expr_kept_raw(JuiExpr *expr, const uint8_t *bytes, uint32_t length, JuiValue *list) {
    (void)length;
    for (uint32_t i = 0; i < expr->kept_used; i++) {
        const JuiKeptList *kept = &expr->kept[i];
        if (kept->program == bytes) {
            *list = value_blank(jui_type_list);
            list->first = kept->first;
            list->count = kept->count;
            expr->scratch_used = 0;
            expr->called.length = 0;
            return true;
        }
    }
    return false;
}
