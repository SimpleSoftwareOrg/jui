#include "edit.h"

#include <string.h>

enum {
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

uint32_t edit_room(const Edit *edit, uint32_t start, uint32_t end) {
    return jui_edit_bytes - (edit->length - (end - start));
}

static void put_between(Edit *edit, uint32_t start, uint32_t end, JuiBytes insert) {
    memmove(edit->bytes + start + insert.length, edit->bytes + end, edit->length - end);
    if (insert.length > 0) {
        memcpy(edit->bytes + start, insert.bytes, insert.length);
    }
    edit->length = edit->length - (end - start) + insert.length;
}

bool edit_replace(Edit *edit, uint32_t low, uint32_t high, JuiBytes insert) {
    JuiBytes text = edit_text(edit);
    uint32_t start = jui_bytes_point_at(text, low);
    uint32_t end = high == low ? start : jui_bytes_point_at(text, high);
    if (end < start) {
        return false;
    }
    if (insert.length > edit_room(edit, start, end)) {
        edit_cut();
        return false;
    }
    JuiBytes gone = {edit->bytes + start, end - start};
    edit->points = edit->points - jui_bytes_points(gone) + jui_bytes_points(insert);
    edit->place = start;
    put_between(edit, start, end, insert);
    edit->caret = low + jui_bytes_points(insert);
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
