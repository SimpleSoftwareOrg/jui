#include "internal.h"

enum {
    decimal_base = 10
};

static const uint8_t digit_glyphs[] = "0123456789";

bool eval_scan_digit(const EvalScan *scan) {
    return scan->spot < scan->text.length && scan->text.bytes[scan->spot] >= '0' && scan->text.bytes[scan->spot] <= '9';
}

int32_t eval_scan_number(EvalScan *scan, uint32_t digits) {
    int32_t value = 0;
    for (uint32_t i = 0; i < digits; i++) {
        scan->fine = scan->fine && eval_scan_digit(scan);
        value = scan->fine ? value * decimal_base + (scan->text.bytes[scan->spot] - '0') : value;
        scan->spot += scan->fine ? 1 : 0;
    }
    return value;
}

bool eval_scan_take(EvalScan *scan, uint8_t byte) {
    bool found = scan->fine && scan->spot < scan->text.length && scan->text.bytes[scan->spot] == byte;
    scan->spot += found ? 1 : 0;
    return found;
}

bool eval_put_number(JuiExpr *expr, int32_t value, uint32_t width) {
    int32_t rest = value < 0 ? -value : value;
    uint32_t count = 1;
    for (int32_t left = rest / decimal_base; left > 0; left /= decimal_base) {
        count++;
    }
    count = count < width ? width : count;
    if (count > jui_expr_scratch_bytes - expr->scratch_used) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        expr->scratch[expr->scratch_used + count - 1 - i] = digit_glyphs[rest % decimal_base];
        rest /= decimal_base;
    }
    expr->scratch_used += count;
    return true;
}
