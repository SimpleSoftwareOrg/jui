#include "context.h"

#include <string.h>

#include "core/host/host.h"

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
    jui_masked_bytes = 768,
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

static uint32_t code_points(JuiBytes text) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        count += (text.bytes[i] & continuation_mask) != continuation_mark ? 1 : 0;
    }
    return count;
}

static uint32_t byte_offset(JuiBytes text, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        bool starts = (text.bytes[i] & continuation_mask) != continuation_mark;
        if (starts && seen == index) {
            return i;
        }
        seen += starts ? 1 : 0;
    }
    return text.length;
}

static uint8_t masked_text[jui_masked_bytes];
static const uint8_t bullet[] = "\xe2\x80\xa2";

static JuiBytes shown(SdkNode node, uint32_t slot, uint32_t style) {
    JuiBytes text = context_text(node, slot);
    if ((style & sdk_text_masked) == 0) {
        return text;
    }
    uint32_t points = code_points(text);
    uint32_t used = 0;
    for (uint32_t i = 0; i < points && used + sizeof bullet - 1 <= sizeof masked_text; i++) {
        memcpy(masked_text + used, bullet, sizeof bullet - 1);
        used += sizeof bullet - 1;
    }
    JuiBytes masked = {masked_text, used};
    return masked;
}

static uint32_t plain(uint32_t style) {
    return style & (sdk_text_masked - 1);
}

SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style, uint32_t max_width) {
    return context_node(node) ? jui_host_text_size(shown(node, slot, style), plain(style), max_width) : 0;
}

void sdk_ink(SdkNode node, uint32_t style) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->ink_count >= jui_ink_cap) {
        frame->refused++;
        return;
    }
    frame->ink_node[frame->ink_count] = node;
    frame->ink_style[frame->ink_count] = style;
    frame->ink_count++;
}

static uint32_t ink_of(const JuiFrame *frame, SdkNode node) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < jui_frame_level_cap && current < frame->nodes; depth++) {
        for (uint32_t i = 0; i < frame->ink_count; i++) {
            if (frame->ink_node[i] == current) {
                return frame->ink_style[i];
            }
        }
        current = frame->parent[current] != current ? frame->parent[current] : frame->nodes;
    }
    return sdk_style_body;
}

void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiBytes text = shown(node, slot, style);
    uint32_t width = sdk_width(frame->size[node]);
    JuiRect rect = {point, jui_host_text_size(text, plain(style), width)};
    uint32_t drawn = plain(style) == sdk_style_body ? ink_of(frame, node) : plain(style);
    if (text.length > 0) {
        context_draw(jui_draw_text, rect, drawn, text);
    }
}

uint32_t sdk_text_length(SdkNode node, uint32_t slot) {
    return context_node(node) ? code_points(context_text(node, slot)) : 0;
}

uint32_t sdk_text_offset(SdkNode node, uint32_t slot, uint32_t style, uint32_t index) {
    return context_node(node) ? jui_host_text_offset(shown(node, slot, style), plain(style), index) : 0;
}

uint32_t sdk_text_index(SdkNode node, uint32_t slot, uint32_t style, uint32_t offset) {
    return context_node(node) ? jui_host_text_index(shown(node, slot, style), plain(style), offset) : 0;
}

typedef struct {
    uint8_t *bytes;
    uint32_t length;
    uint32_t caret;
    uint32_t anchor;
} Edit;

static void remove_points(Edit *edit, uint32_t low, uint32_t high) {
    JuiBytes text = {edit->bytes, edit->length};
    uint32_t start = byte_offset(text, low);
    uint32_t end = byte_offset(text, high);
    memmove(edit->bytes + start, edit->bytes + end, edit->length - end);
    edit->length -= end - start;
    edit->caret = low;
    edit->anchor = low;
}

static uint32_t encode_point(uint32_t code_point, uint8_t *out) {
    if (code_point < one_byte_limit) {
        out[0] = byte_of(code_point);
        return 1;
    }
    uint32_t count = code_point < two_byte_limit ? two_bytes : code_point < three_byte_limit ? three_bytes : four_bytes;
    uint32_t lead = count == two_bytes ? lead_two : count == three_bytes ? lead_three : lead_four;
    for (uint32_t i = count - 1; i > 0; i--) {
        out[i] = byte_of(continuation_mark | (code_point & low_six));
        code_point >>= six_bits;
    }
    out[0] = byte_of(lead | code_point);
    return count;
}

static bool insert_point(Edit *edit, uint32_t code_point) {
    uint8_t encoded[sizeof(uint32_t)];
    uint32_t count = encode_point(code_point, encoded);
    if (count > jui_edit_bytes - edit->length) {
        return false;
    }
    JuiBytes text = {edit->bytes, edit->length};
    uint32_t start = byte_offset(text, edit->caret);
    memmove(edit->bytes + start + count, edit->bytes + start, edit->length - start);
    memcpy(edit->bytes + start, encoded, count);
    edit->length += count;
    edit->caret++;
    edit->anchor = edit->caret;
    return true;
}

static bool apply_edit(Edit *edit, uint32_t kind, uint32_t argument) {
    uint32_t total = code_points((JuiBytes){edit->bytes, edit->length});
    uint32_t low = context_min(edit->caret, edit->anchor);
    uint32_t high = edit->caret > edit->anchor ? edit->caret : edit->anchor;
    if (low != high) {
        remove_points(edit, low, high);
    } else if (kind == sdk_edit_erase_back && edit->caret > 0) {
        remove_points(edit, edit->caret - 1, edit->caret);
    } else if (kind == sdk_edit_erase_forward && edit->caret < total) {
        remove_points(edit, edit->caret, edit->caret + 1);
    }
    return kind != sdk_edit_insert || insert_point(edit, argument);
}

static void store(uint32_t node, JuiBytes path, const Edit *edit) {
    LocalValue value = {records_value_string, 0, {edit->bytes, edit->length}};
    context_write(node, path, &value);
}

static uint32_t change_text(SdkNode node, uint32_t slot, uint32_t kind, uint32_t argument) {
    JuiEngine *engine = context_engine();
    JuiBytes path = {0, 0};
    JuiBytes text = context_text(node, slot);
    if (!context_slot_path(node, slot, &path) || text.length > jui_edit_bytes) {
        return sdk_node_none;
    }
    memcpy(engine->edit, text.bytes, text.length);
    Edit edit = {engine->edit, text.length, engine->focus.caret, engine->focus.anchor};
    if (!apply_edit(&edit, kind, argument)) {
        return sdk_node_none;
    }
    store(node, path, &edit);
    engine->focus.caret = edit.caret;
    engine->focus.anchor = edit.anchor;
    return edit.caret;
}

static uint32_t move_caret(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    JuiFocus *focus = &context_engine()->focus;
    uint32_t total = code_points(context_text(node, slot));
    if (edit == sdk_edit_caret || edit == sdk_edit_anchor) {
        return context_min(edit == sdk_edit_caret ? focus->caret : focus->anchor, total);
    }
    focus->caret = context_min(argument, total);
    focus->anchor = edit == sdk_edit_caret_to ? focus->caret : focus->anchor;
    return focus->caret;
}

uint32_t sdk_text_edit(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    bool query = edit == sdk_edit_caret || edit == sdk_edit_anchor;
    if (!context_node(node) || sdk_focused(node) == 0) {
        return query ? 0 : sdk_node_none;
    }
    if (query || edit == sdk_edit_caret_to || edit == sdk_edit_select_to) {
        return move_caret(node, slot, edit, argument);
    }
    return change_text(node, slot, edit, argument);
}
