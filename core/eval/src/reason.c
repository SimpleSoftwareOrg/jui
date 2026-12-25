#include "route.h"

#include <string.h>

enum {
    reason_cap = 192
};

static uint8_t reason_text[reason_cap];
static JuiBytes reason = {reason_text, 0};

JuiBytes jui_eval_reason(void) {
    return reason;
}

static void note(JuiBytes text) {
    uint32_t left = reason_cap - reason.length;
    uint32_t length = text.length < left ? text.length : left;
    if (length > 0) {
        memcpy(reason_text + reason.length, text.bytes, length);
    }
    reason.length += length;
}

void eval_note_clear(void) {
    reason.length = 0;
}

void eval_note_reset(const char *text, JuiBytes detail) {
    eval_note_clear();
    note(jui_bytes_of(text));
    note(detail);
}

JuiExprStatus eval_fail_raw(const char *text, const uint8_t *bytes, uint32_t length) {
    eval_note_reset(text, (JuiBytes){bytes, length});
    return jui_expr_type_error;
}
