#include "items.h"

#include <string.h>

static const uint8_t digit_glyphs[] = "0123456789";

static ItemPath item_path;

uint32_t items_digits(uint8_t *out, uint32_t number) {
    uint32_t count = 1;
    for (uint32_t rest = number / items_decimal_base; rest > 0; rest /= items_decimal_base) {
        count++;
    }
    for (uint32_t i = count; i > 0; i--) {
        out[i - 1] = digit_glyphs[number % items_decimal_base];
        number /= items_decimal_base;
    }
    return count;
}

bool items_open(JuiBytes base) {
    if (base.length + 1 + items_digit_cap > sizeof item_path.bytes) {
        return false;
    }
    memcpy(item_path.bytes, base.bytes, base.length);
    item_path.bytes[base.length] = '/';
    item_path.base = base.length + 1;
    return true;
}

JuiBytes items_array(void) {
    return (JuiBytes){item_path.bytes, item_path.base - 1};
}

JuiBytes items_path(uint32_t index) {
    uint32_t length = item_path.base + items_digits(item_path.bytes + item_path.base, index);
    return (JuiBytes){item_path.bytes, length};
}

bool items_text(JuiValue list, uint32_t index, JuiBytes *text) {
    JuiEngine *engine = context_engine();
    return jui_expr_text(&engine->expr, jui_expr_item(&engine->expr, &engine->data, list, index), text) == jui_expr_ok;
}

uint32_t items_find(JuiValue list, JuiBytes wanted) {
    uint32_t count = jui_expr_length(&context_engine()->data, list);
    for (uint32_t i = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        bool same = items_text(list, i, &text) && text.length == wanted.length;
        if (same && (text.length == 0 || memcmp(text.bytes, wanted.bytes, text.length) == 0)) {
            return i;
        }
    }
    return jui_row_none;
}
