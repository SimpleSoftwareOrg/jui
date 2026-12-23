#include "edit.h"

#include <string.h>

enum {
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    byte_mask = 0xff,
    two_byte_limit = 0x800,
    three_byte_limit = 0x10000,
    one_byte_limit = 0x80,
    six_bits = 6,
    low_six = 0x3f,
    lead_two = 0xc0,
    lead_three = 0xe0,
    lead_four = 0xf0,
    two_bytes = 2,
    three_bytes = 3,
    four_bytes = 4
};

static uint8_t byte_of(uint32_t value) {
    return value & byte_mask;
}

static bool starts_point(uint8_t byte) {
    return (byte & continuation_mask) != continuation_mark;
}

uint32_t edit_points(JuiBytes text) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        count += starts_point(text.bytes[i]) ? 1 : 0;
    }
    return count;
}

uint32_t edit_byte(JuiBytes text, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        bool starts = starts_point(text.bytes[i]);
        if (starts && seen == index) {
            return i;
        }
        seen += starts ? 1 : 0;
    }
    return text.length;
}

uint32_t edit_index(JuiBytes text, uint32_t byte) {
    JuiBytes head = {text.bytes, byte < text.length ? byte : text.length};
    return edit_points(head);
}

JuiBytes edit_text(const Edit *edit) {
    JuiBytes text = {edit->bytes, edit->length};
    return text;
}

uint32_t edit_low(const Edit *edit) {
    return edit->caret < edit->anchor ? edit->caret : edit->anchor;
}

uint32_t edit_high(const Edit *edit) {
    return edit->caret > edit->anchor ? edit->caret : edit->anchor;
}

bool edit_replace(Edit *edit, uint32_t low, uint32_t high, JuiBytes insert) {
    JuiBytes text = edit_text(edit);
    uint32_t start = edit_byte(text, low);
    uint32_t end = edit_byte(text, high);
    if (end < start || insert.length > jui_edit_bytes - (edit->length - (end - start))) {
        return false;
    }
    memmove(edit->bytes + start + insert.length, edit->bytes + end, edit->length - end);
    if (insert.length > 0) {
        memcpy(edit->bytes + start, insert.bytes, insert.length);
    }
    edit->length = edit->length - (end - start) + insert.length;
    edit->caret = low + edit_points(insert);
    edit->anchor = edit->caret;
    return true;
}

uint32_t edit_encode(uint32_t code_point, uint8_t *out) {
    if (code_point < one_byte_limit) {
        out[0] = byte_of(code_point);
        return 1;
    }
    uint32_t count = code_point < two_byte_limit ? two_bytes : code_point < three_byte_limit ? three_bytes : four_bytes;
    uint32_t lead = count == two_bytes ? lead_two : count == three_bytes ? lead_three : lead_four;
    uint32_t rest = code_point;
    for (uint32_t i = count - 1; i > 0; i--) {
        out[i] = byte_of(continuation_mark | (rest & low_six));
        rest >>= six_bits;
    }
    out[0] = byte_of(lead | rest);
    return count;
}
