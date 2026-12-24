#include "pass.h"

#include <string.h>

enum {
    told_shown = 4,
    told_byte = 8
};

static bool holds(JuiBytes told, JuiBytes words) {
    for (uint32_t at = 0; at + words.length <= told.length; at++) {
        if (memcmp(told.bytes + at, words.bytes, words.length) == 0) {
            return true;
        }
    }
    return false;
}

static bool lies_in(const JuiFrame *frame, uint32_t node, uint32_t outer) {
    return pass_node(frame, outer) && (outer == node || jui_frame_within(frame, node, outer));
}

static bool entry_says(const Pass *pass, const JuiA11y *entry, JuiBytes words) {
    if (holds(jui_frame_name(pass->engine, entry->node, entry->text_offset, entry->text_length), words)) {
        return true;
    }
    return holds((JuiBytes){pass->frame->text + entry->value_offset, entry->value_length}, words);
}

static bool entries_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (lies_in(frame, node, frame->a11y[i].node) && entry_says(pass, &frame->a11y[i], words)) {
            return true;
        }
    }
    return false;
}

static bool rows_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        if (lies_in(frame, node, entry->node) && holds(jui_frame_name(pass->engine, entry->node, entry->text_offset, entry->text_length), words)) {
            return true;
        }
    }
    return false;
}

static bool notes_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->description_count; i++) {
        const JuiDescription *note = &frame->descriptions[i];
        if (lies_in(frame, node, note->node) && holds((JuiBytes){frame->text + note->offset, note->length}, words)) {
            return true;
        }
    }
    return false;
}

static JuiBytes uncut(JuiBytes words) {
    static const uint8_t dots[] = {0xE2, 0x80, 0xA6};
    uint32_t length = sizeof dots;
    if (words.length >= length && memcmp(words.bytes + words.length - length, dots, length) == 0) {
        words.length -= length;
    }
    return words;
}

static uint32_t first_bytes(JuiBytes words) {
    uint32_t packed = 0;
    for (uint32_t i = 0; i < told_shown && i < words.length; i++) {
        packed |= (uint32_t)words.bytes[i] << (i * told_byte);
    }
    return packed;
}

void rule_told(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (!pass_words(draw) || !pass_node(frame, draw->node) || jui_frame_hidden(frame, draw->node)) {
            continue;
        }
        JuiBytes words = uncut(jui_frame_words(frame, draw));
        if (words.length == 0 || sdk_width(pass_text_seen(frame, draw).size) == 0) {
            continue;
        }
        if (!entries_say(pass, draw->node, words) && !rows_say(pass, draw->node, words) && !notes_say(pass, draw->node, words)) {
            pass_found(pass, "told", draw->node, first_bytes(words));
        }
    }
}
