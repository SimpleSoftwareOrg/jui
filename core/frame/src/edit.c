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

static const uint8_t byte_values[] = {
    0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,
    26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,
    52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,
    78,  79,  80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,  96,  97,  98,  99,  100, 101, 102, 103,
    104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129,
    130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155,
    156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181,
    182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
    208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233,
    234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

static uint8_t byte_of(uint32_t value) {
    return byte_values[value & byte_mask];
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
