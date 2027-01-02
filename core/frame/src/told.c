#include "context.h"
#include "rt/conv.h"

#include <string.h>

enum {
    told_row = 0x7ffffffe,
    number_base = 10,
    continuation_mask = 0xc0,
    continuation = 0x80
};

static const char several[] = " fields need attention. ";
static const uint8_t repeat[] = {0xc2, 0xa0};

typedef struct {
    uint8_t bytes[jui_told_bytes + sizeof several + number_base];
    uint32_t length;
} Line;

static uint32_t tail_room(const JuiEngine *engine) {
    return engine->tried.waits && engine->tried.again ? sizeof repeat : 0;
}

bool context_told_again(const JuiTold *told) {
    uint32_t tail = sizeof repeat;
    return told->count > 0 && (told->length < tail || memcmp(told->text + told->length - tail, repeat, tail) != 0);
}

static void add(JuiTold *told, JuiBytes text) {
    uint32_t room = jui_told_bytes - tail_room(context_engine()) - told->length;
    uint32_t length = context_min(text.length, room);
    while (length > 0 && length < text.length && (text.bytes[length] & continuation_mask) == continuation) {
        length--;
    }
    uint32_t word = length;
    while (word > 0 && word < text.length && text.bytes[word] != ' ') {
        word--;
    }
    length = word > 0 ? word : length;
    memcpy(told->text + told->length, text.bytes, length);
    told->length += length;
}

static void put_note(JuiTold *told, uint32_t node, bool named) {
    sdk_scratch_clear();
    (void)sdk_check_note(node, 0);
    JuiBytes note = context_text(node, sdk_ref_scratch);
    if (note.length == 0) {
        return;
    }
    if (named) {
        add(told, jui_bytes_of(": "));
    }
    add(told, note);
}

static void start(JuiTold *told, uint32_t node, const JuiA11y *entry) {
    const JuiEngine *engine = context_engine();
    *told = (JuiTold){.cause = engine->input_cause, .surface = engine->surface};
    bool unread = entry->text_length == jui_name_unread;
    JuiBytes name = unread ? context_text(node, entry->text_offset) : jui_frame_text(&engine->frame, entry->text_offset, entry->text_length);
    add(told, name);
    put_note(told, node, name.length > 0);
    uint32_t tail = tail_room(engine);
    if (tail > 0) {
        memcpy(told->text + told->length, repeat, tail);
        told->length += tail;
    }
}

void context_told_count(uint32_t node, const JuiA11y *entry) {
    JuiEngine *engine = context_engine();
    JuiTold *told = &engine->told;
    if (told->count == 0 || told->cause != engine->input_cause || told->surface != engine->surface) {
        start(told, node, entry);
    }
    told->count++;
}

static void judge(uint32_t node, const JuiA11y *entry, bool wrong, uint32_t flags) {
    JuiEngine *engine = context_engine();
    bool was = (flags >> context_flag_wrong & 1) != 0;
    if (!wrong) {
        engine->told.count = was && !engine->tried.waits ? 0 : engine->told.count;
        return;
    }
    if (was || (flags >> context_flag_hushed & 1) == 0 || sdk_check_notes(node) == 0) {
        return;
    }
    context_told_count(node, entry);
}

void context_wrong(uint32_t node, const JuiA11y *entry, bool wrong, bool tried) {
    if (!tried) {
        judge(node, entry, wrong, context_local_flags(node));
    }
    context_set_local_flags(node, 1u << context_flag_wrong, wrong);
}

static void put(Line *line, const void *bytes, uint32_t length) {
    memcpy(line->bytes + line->length, bytes, length);
    line->length += length;
}

static void put_count(Line *line, uint32_t count) {
    uint32_t unit = 1;
    while (count / unit >= number_base) {
        unit *= number_base;
    }
    for (; unit > 0; unit /= number_base) {
        put(line, &"0123456789"[count / unit % number_base], 1);
    }
}

void jui_told_line(JuiEngine *engine) {
    JuiTold *told = &engine->told;
    JuiFrame *frame = &engine->frame;
    if (told->count == 0 || told->surface != engine->surface || frame->a11y_rows.count >= jui_a11y_row_cap) {
        return;
    }
    Line line = {{0}, 0};
    if (told->count > 1) {
        put_count(&line, told->count);
        put(&line, several, sizeof several - 1);
    }
    put(&line, told->text, told->length);
    JuiA11yRow *row = &frame->a11y_rows.rows[frame->a11y_rows.count++];
    *row = (JuiA11yRow){.row = told_row, .role = sdk_role_status, .flags = sdk_a11y_live_polite};
    row->point = sdk_point(0, sdk_height(engine->viewport));
    row->size = sdk_size(1, 1);
    row->text_offset = context_keep_text((JuiBytes){line.bytes, line.length});
    row->text_length = conv_at_most_u16(frame->text_used - row->text_offset);
}
