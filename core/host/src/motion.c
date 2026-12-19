#include "core/host/host.h"
#include "text/edit/edit.h"

enum {
    continuation_mask = 0xc0,
    continuation_mark = 0x80
};

static uint32_t byte_at(JuiBytes text, uint32_t index) {
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < text.length; byte++) {
        bool starts = (text.bytes[byte] & continuation_mask) != continuation_mark;
        if (starts && points == index) {
            return byte;
        }
        points += starts ? 1 : 0;
    }
    return text.length;
}

static uint32_t index_at(JuiBytes text, uint32_t end) {
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < end && byte < text.length; byte++) {
        points += (text.bytes[byte] & continuation_mask) != continuation_mark ? 1 : 0;
    }
    return points;
}

static uint32_t moved(struct text_span span, uint32_t byte, JuiMotion motion) {
    switch (motion) {
    case jui_motion_cluster_next: return text_edit_next_cluster(span, byte);
    case jui_motion_cluster_previous: return text_edit_previous_cluster(span, byte);
    case jui_motion_word_next: return text_edit_next_word(span, byte);
    case jui_motion_word_previous: return text_edit_previous_word(span, byte);
    case jui_motion_word_start: return text_edit_word_at(span, byte).start;
    default: return text_edit_word_at(span, byte).end;
    }
}

uint32_t jui_host_text_move(JuiBytes text, uint32_t index, JuiMotion motion) {
    struct text_span span = {text.bytes, text.length};
    return index_at(text, moved(span, byte_at(text, index), motion));
}
