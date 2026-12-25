#include "pass.h"

#include "core/frame/names.h"

#include <string.h>

enum {
    told_shown = 4,
    told_byte = 8,
    told_ten = 10
};

static bool holds(JuiBytes told, JuiBytes words) {
    for (uint32_t offset = 0; offset + words.length <= told.length; offset++) {
        if (memcmp(told.bytes + offset, words.bytes, words.length) == 0) {
            return true;
        }
    }
    return pass_shortens(told, words);
}

static bool tells_for(const JuiFrame *frame, uint32_t node, uint32_t teller) {
    return pass_node(frame, teller) && (teller == node || jui_frame_within(frame, node, teller) || jui_frame_within(frame, teller, node));
}

static JuiBytes said(const Pass *pass, uint32_t node, uint32_t offset, uint32_t length) {
    return length == jui_name_unread ? jui_frame_name(pass->engine, node, offset, length) : jui_frame_text(pass->frame, offset, length);
}

static bool entry_says(const Pass *pass, const JuiA11y *entry, JuiBytes words) {
    if (holds(said(pass, entry->node, entry->text_offset, entry->text_length), words)) {
        return true;
    }
    return holds(said(pass, entry->node, entry->value_offset, entry->value_length), words);
}

static bool entries_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (tells_for(frame, node, frame->a11y[i].node) && entry_says(pass, &frame->a11y[i], words)) {
            return true;
        }
    }
    return false;
}

static bool rows_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        if (tells_for(frame, node, entry->node) && holds(said(pass, entry->node, entry->text_offset, entry->text_length), words)) {
            return true;
        }
    }
    return false;
}

static bool notes_say(const Pass *pass, uint32_t node, JuiBytes words) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->description_count; i++) {
        const JuiDescription *note = &frame->descriptions[i];
        if (tells_for(frame, node, note->node) && holds(said(pass, note->node, note->offset, note->length), words)) {
            return true;
        }
    }
    return false;
}

static uint32_t number_of(JuiBytes words) {
    uint32_t number = 0;
    for (uint32_t i = 0; i < words.length; i++) {
        if (words.bytes[i] < '0' || words.bytes[i] > '9' || number > jui_a11y_cap) {
            return 0;
        }
        number = number * told_ten + (words.bytes[i] - '0');
    }
    return number;
}

static bool place_says(const JuiFrame *frame, uint32_t node, JuiBytes words) {
    uint32_t number = number_of(words);
    bool numbered = false;
    bool item = false;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        numbered = numbered || (entry->node == node && (entry->flags & sdk_a11y_positioned) != 0);
        bool there = number > 0 && number <= frame->count[node] && entry->node == frame->first[node] + number - 1;
        item = item || (there && entry->role == sdk_role_text && entry->text_length > 0);
    }
    return numbered && item;
}

static JuiBytes uncut(JuiBytes words) {
    static const uint8_t dots[] = {0xE2, 0x80, 0xA6};
    uint32_t length = sizeof dots;
    if (words.length >= length && memcmp(words.bytes + words.length - length, dots, length) == 0) {
        words.length -= length;
    }
    return words;
}

static bool masked(JuiBytes words) {
    static const uint8_t bullet[] = {0xE2, 0x80, 0xA2};
    uint32_t length = sizeof bullet;
    uint32_t offset = 0;
    while (offset + length <= words.length && memcmp(words.bytes + offset, bullet, length) == 0) {
        offset += length;
    }
    return offset == words.length;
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
        if (masked(words) || sdk_width(pass_text_seen(frame, draw).size) == 0) {
            continue;
        }
        if (!entries_say(pass, draw->node, words) && !rows_say(pass, draw->node, words) && !notes_say(pass, draw->node, words) && !place_says(frame, draw->node, words)) {
            pass_found(pass, "told", draw->node, first_bytes(words));
        }
    }
}
