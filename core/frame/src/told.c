#include "context.h"

#include <string.h>

enum {
    told_row = 0x7ffffffe,
    number_base = 10,
    continuation_mask = 0xc0,
    continuation = 0x80
};

static const char several[] = " fields need attention. ";

typedef struct {
    uint8_t bytes[jui_told_bytes + sizeof several + number_base];
    uint32_t length;
} Line;

static void add(JuiTold *told, JuiBytes text) {
    uint32_t room = jui_told_bytes - told->length;
    uint32_t length = context_min(text.length, room);
    while (length > 0 && length < text.length && (text.bytes[length] & continuation_mask) == continuation) {
        length--;
    }
    memcpy(told->text + told->length, text.bytes, length);
    told->length += length;
}

static void start(JuiTold *told, uint32_t node, const JuiA11y *entry) {
    const JuiEngine *engine = context_engine();
    *told = (JuiTold){.cause = engine->input_cause, .surface = engine->surface, .row = engine->frame.row[node], .item = engine->frame.item[node]};
    bool unread = entry->text_length == jui_name_unread;
    JuiBytes name = unread ? context_text(node, entry->text_offset) : jui_frame_text(&engine->frame, entry->text_offset, entry->text_length);
    add(told, name);
    if (name.length > 0) {
        add(told, jui_bytes_of(": "));
    }
    sdk_scratch_clear();
    (void)sdk_check_note(node, 0);
    add(told, context_text(node, sdk_ref_scratch));
}

static void judge(uint32_t node, const JuiA11y *entry, bool wrong) {
    JuiEngine *engine = context_engine();
    JuiTold *told = &engine->told;
    if (!wrong) {
        bool cured = told->row == engine->frame.row[node] && told->item == engine->frame.item[node];
        told->count = cured ? 0 : told->count;
        return;
    }
    uint32_t flags = context_local_flags(node);
    if ((flags >> context_flag_wrong & 1) != 0 || (flags >> context_flag_hushed & 1) == 0 || sdk_check_notes(node) == 0) {
        return;
    }
    if (told->count == 0 || told->cause != engine->input_cause || told->surface != engine->surface) {
        start(told, node, entry);
    }
    told->count++;
}

void context_wrong(uint32_t node, const JuiA11y *entry, bool wrong) {
    judge(node, entry, wrong);
    context_set_local_flag(node, context_flag_wrong, wrong);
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
    bool heard = told->count == 1 && told->cause == engine->input_cause && engine->focus.row == told->row && engine->focus.item == told->item;
    told->count = heard ? 0 : told->count;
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
    row->text_length = frame->text_used - row->text_offset;
}
