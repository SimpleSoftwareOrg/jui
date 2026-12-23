#include "route.h"

enum {
    reason_cap = 192
};

static uint8_t reason_text[reason_cap];
static JuiBytes reason = {reason_text, 0};

JuiBytes jui_eval_reason(void) {
    return reason;
}

static void note(JuiBytes text) {
    for (uint32_t i = 0; i < text.length && reason.length < reason_cap; i++) {
        reason_text[reason.length] = text.bytes[i];
        reason.length++;
    }
}

void eval_note_clear(void) {
    reason.length = 0;
}

void eval_note_reset(const char *text, JuiBytes detail) {
    eval_note_clear();
    note(jui_bytes_of(text));
    note(detail);
}

JuiExprStatus eval_fail(const char *text, JuiBytes detail) {
    eval_note_reset(text, detail);
    return jui_expr_type_error;
}
