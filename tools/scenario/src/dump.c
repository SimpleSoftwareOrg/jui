#include <inttypes.h>
#include <string.h>

#include "core/frame/editing.h"
#include "core/frame/names.h"
#include "runner.h"

enum {
    decimal = 10,
    digits_capacity = 24
};

static const char *const kind_names[] = {"absent", "null", "bool", "number", "string", "object", "array"};

bool runner_hex(FILE *file, const uint8_t *bytes, uint32_t length) {
    bool done = true;
    for (uint32_t i = 0; i < length && done; i++) {
        done = fprintf(file, "%02x", bytes[i]) > 0;
    }
    return done && fputc(length == 0 ? '-' : '\n', file) != EOF && (length != 0 || fputc('\n', file) != EOF);
}

static const char digit_characters[] = "0123456789";

static uint32_t digits_of(JuiNumber number, char *digits) {
    uint64_t magnitude = number.mantissa < 0 ? 0 - (uint64_t)number.mantissa : (uint64_t)number.mantissa;
    uint32_t used = 0;
    while ((magnitude > 0 || used <= number.scale) && used < digits_capacity) {
        digits[used] = digit_characters[magnitude % decimal];
        used++;
        magnitude /= decimal;
    }
    return used;
}

static bool print_number(FILE *file, JuiNumber number) {
    static char digits[digits_capacity];
    uint32_t used = digits_of(number, digits);
    bool done = number.mantissa >= 0 || fputc('-', file) != EOF;
    for (uint32_t i = used; i > 0 && done; i--) {
        bool point = i == number.scale;
        done = (!point || fputc('.', file) != EOF) && fputc(digits[i - 1], file) != EOF;
    }
    return done && fputc('\n', file) != EOF;
}

static bool print_scalar(FILE *file, const JuiData *data, uint32_t node, JuiKind kind) {
    if (kind == jui_kind_bool) {
        return fputs(jui_data_flag(data, node) ? "true\n" : "false\n", file) >= 0;
    }
    if (kind == jui_kind_number) {
        return print_number(file, jui_data_number(data, node));
    }
    JuiBytes text = jui_data_text(data, node);
    return runner_hex(file, text.bytes, text.length);
}

static bool print_value(FILE *file, const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    bool done = fprintf(file, "%s ", kind <= jui_kind_array ? kind_names[kind] : "unknown") > 0;
    if (kind == jui_kind_bool || kind == jui_kind_number || kind == jui_kind_string) {
        return done && print_scalar(file, data, node, kind);
    }
    if (kind == jui_kind_object || kind == jui_kind_array) {
        return done && fprintf(file, "%u\n", jui_data_count(data, node)) > 0;
    }
    return done && fputs("-\n", file) >= 0;
}

static bool dump_paths(FILE *file, const JuiEngine *engine, JuiBytes paths) {
    uint32_t start = 0;
    bool done = true;
    for (uint32_t i = 0; i < paths.length && done; i++) {
        if (paths.bytes[i] != 0) {
            continue;
        }
        JuiBytes path = {paths.bytes + start, i - start};
        uint32_t node = jui_data_find(&engine->data, jui_data_root(&engine->data, engine->surface), path);
        done = fprintf(file, "data %.*s ", (int)path.length, (const char *)path.bytes) > 0 && print_value(file, &engine->data, node);
        start = i + 1;
    }
    return done;
}

static bool dump_outbox(FILE *file, const JuiEngine *engine) {
    JuiBytes outbox = jui_engine_outbox(engine);
    uint32_t offset = 0;
    bool done = true;
    while (done && offset + records_header_bytes <= outbox.length) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        done = header.length >= records_header_bytes && header.length <= outbox.length - offset;
        done = done && fputs(header.kind == records_kind_action ? "action " : "record ", file) >= 0;
        done = done && runner_hex(file, outbox.bytes + offset, header.length);
        offset += done ? header.length : 0;
    }
    return done;
}

static bool dump_draw(FILE *file, const JuiEngine *engine, const JuiDraw *draw) {
    bool shape = draw->kind >= jui_draw_stroke && draw->kind <= jui_draw_arc;
    JuiBytes text = shape ? (JuiBytes){0, 0} : jui_engine_draw_text(engine, draw);
    bool done = fprintf(file, "draw %u %u %u %u %u %u %u ", draw->kind, sdk_left(draw->point), sdk_top(draw->point), sdk_width(draw->size),
                        sdk_height(draw->size), draw->style, draw->clip) > 0;
    return done && runner_hex(file, text.bytes, text.length);
}

static bool dump_draws(FILE *file, const JuiEngine *engine) {
    bool done = true;
    for (uint32_t i = 0; i < engine->frame.draw_count && done; i++) {
        done = dump_draw(file, engine, &engine->frame.draws[i]);
    }
    return done;
}

static bool ends_cut(JuiBytes text) {
    static const uint8_t mark[] = {0xE2, 0x80, 0xA6};
    return text.length >= sizeof mark && memcmp(text.bytes + text.length - sizeof mark, mark, sizeof mark) == 0;
}

static uint32_t past_own_clip(const JuiFrame *frame, const JuiDraw *draw) {
    if (draw->clip != frame->inner[draw->node] || draw->clip == frame->clip[draw->node] || draw->clip > frame->clip_count) {
        return 0;
    }
    JuiRect clip = frame->clips[draw->clip - 1];
    uint32_t end = sdk_left(draw->point) + sdk_width(draw->size);
    uint32_t edge = sdk_left(clip.point) + sdk_width(clip.size) + (draw->style >> sdk_text_width_shift);
    return end > edge ? end - edge : 0;
}

static bool dump_cut(FILE *file, const JuiEngine *engine, const JuiDraw *draw) {
    const JuiFrame *frame = &engine->frame;
    JuiBytes text = jui_engine_draw_text(engine, draw);
    uint32_t past = past_own_clip(frame, draw);
    bool cut = past > 0 || (draw->text_offset < jui_text_in_place && ends_cut(text));
    if (!cut || jui_frame_hidden(frame, draw->node)) {
        return true;
    }
    JuiShift shift = jui_frame_content_shift(frame, draw->node);
    uint32_t slot = frame->row[draw->node] != jui_row_none ? jui_component_slot_id(&engine->tables, frame->row[draw->node]) : RECORDS_NONE;
    bool done = fprintf(file, "cut %u %u %" PRId64 " %" PRId64 " %u %u ", slot, invariant_place(frame, draw->node), (int64_t)sdk_left(draw->point) - shift.across,
                        (int64_t)sdk_top(draw->point) - shift.down, sdk_height(draw->size), past) > 0;
    return done && runner_hex(file, text.bytes, text.length);
}

static bool dump_cuts(FILE *file, const JuiEngine *engine) {
    bool done = true;
    for (uint32_t i = 0; i < engine->frame.draw_count && done; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        done = draw->kind != jui_draw_text || draw->node >= engine->frame.nodes || dump_cut(file, engine, draw);
    }
    return done;
}

static bool dump_a11y(FILE *file, const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    bool done = true;
    for (uint32_t i = 0; i < frame->a11y_count && done; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        uint32_t row = entry->node < frame->nodes ? frame->row[entry->node] : RECORDS_NONE;
        uint32_t slot = row != RECORDS_NONE ? jui_component_slot_id(&engine->tables, row) : RECORDS_NONE;
        uint32_t item = invariant_place(frame, entry->node);
        done = fprintf(file, "a11y %u %u %u %u\n", slot, item, entry->role, entry->flags) > 0;
    }
    return done;
}

static bool dump_row(FILE *file, JuiEngine *engine, const JuiA11yRow *entry) {
    const JuiFrame *frame = &engine->frame;
    uint32_t row = entry->node < frame->nodes ? frame->row[entry->node] : RECORDS_NONE;
    uint32_t slot = row != RECORDS_NONE ? jui_component_slot_id(&engine->tables, row) : RECORDS_NONE;
    bool done = fprintf(file, "a11y_row %u %u %u %u %u %u %u %u %u %u ", slot, entry->row, entry->column, entry->role, entry->flags,
                        entry->down[0], entry->down[1], entry->across[0], entry->across[1], entry->level) > 0;
    JuiBytes name = jui_frame_name(engine, entry->node, entry->text_offset, entry->text_length);
    return done && runner_hex(file, name.bytes, name.length);
}

static bool dump_rows(FILE *file, JuiEngine *engine) {
    bool done = true;
    for (uint32_t i = 0; i < engine->frame.a11y_rows.count && done; i++) {
        done = dump_row(file, engine, &engine->frame.a11y_rows.rows[i]);
    }
    return done;
}

static bool dump_place(FILE *file, const JuiFrame *frame, const JuiTarget *target, uint32_t slot) {
    JuiShift shift = jui_frame_content_shift(frame, target->node);
    int64_t left = (int64_t)sdk_left(target->rect.point) - shift.across;
    int64_t top = (int64_t)sdk_top(target->rect.point) - shift.down;
    uint32_t hidden = target->node < frame->nodes && jui_frame_hidden(frame, target->node) ? 1 : 0;
    return fprintf(file, "place %u %u %" PRId64 " %" PRId64 " %u %u %u\n", slot, invariant_place(frame, target->node), left, top, sdk_width(target->rect.size),
                   sdk_height(target->rect.size), hidden) > 0;
}

static bool dump_targets(FILE *file, const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    bool done = true;
    for (uint32_t i = 0; i < frame->target_count && done; i++) {
        const JuiTarget *target = &frame->targets[i];
        uint32_t slot = target->row != jui_row_none ? jui_component_slot_id(&engine->tables, target->row) : RECORDS_NONE;
        uint32_t width = sdk_width(target->rect.size);
        uint32_t height = sdk_height(target->rect.size);
        done = fprintf(file, "target %u %u %u %u\n", slot, invariant_place(frame, target->node), width, height) > 0;
        done = done && dump_place(file, frame, target, slot);
    }
    return done;
}

bool runner_save(const char *directory, const char *name, JuiBytes bytes) {
    static char path[path_capacity];
    int written = snprintf(path, sizeof path, "%s/%s", directory, name);
    FILE *file = written > 0 && (size_t)written < sizeof path ? fopen(path, "wb") : 0;
    bool done = file != 0 && fwrite(bytes.bytes, 1, bytes.length, file) == bytes.length;
    return file != 0 && fclose(file) == 0 && done;
}

static bool dump_caret(FILE *file, JuiEngine *engine) {
    JuiEditState state;
    if (!jui_frame_edit_state(engine, &state)) {
        return fprintf(file, "caret none\nedit none\n") > 0;
    }
    JuiRect caret = state.caret;
    bool done = fprintf(file, "caret %u %u %u %u\n", sdk_left(caret.point), sdk_top(caret.point), sdk_width(caret.size), sdk_height(caret.size)) > 0;
    return done && fprintf(file, "edit %u %u %u %u\n", state.selection_start, state.selection_end, state.compose_start, state.compose_end) > 0;
}

static uint32_t focused_place(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->row[node] == engine->focus.row && frame->item[node] == engine->focus.item) {
            return invariant_place(frame, node);
        }
    }
    return engine->focus.item;
}

enum dumped_keyboard { dumped_keyboard_none, dumped_keyboard_text, dumped_keyboard_number };

static uint32_t asked_keyboard(JuiEngine *engine) {
    JuiEditState state;
    if (!jui_frame_wants_keyboard(engine) || !jui_frame_edit_state(engine, &state)) {
        return dumped_keyboard_none;
    }
    return (state.flags & sdk_editor_number) != 0 ? dumped_keyboard_number : dumped_keyboard_text;
}

static bool dump_focus(FILE *file, JuiEngine *engine) {
    uint32_t row = engine->focus.row;
    uint32_t slot = row != jui_row_none ? jui_component_slot_id(&engine->tables, row) : RECORDS_NONE;
    bool done = fprintf(file, "focus %u %u\n", slot, row != jui_row_none ? focused_place(engine) : RECORDS_NONE) > 0;
    uint32_t first = engine->frame.modal_first <= engine->frame.target_count ? engine->frame.modal_first : RECORDS_NONE;
    done = done && fprintf(file, "cursor %u\n", jui_engine_cursor(engine)) > 0;
    done = done && fprintf(file, "keyboard %u\n", asked_keyboard(engine)) > 0;
    const JuiPress *press = &engine->press;
    uint32_t pressed = press->place.row != jui_row_none ? jui_component_slot_id(&engine->tables, press->place.row) : RECORDS_NONE;
    done = done && fprintf(file, "pressed %u %u %u\n", pressed, press->place.item, press->part) > 0;
    return done && fprintf(file, "modal %u\n", first) > 0;
}

bool runner_dump(FILE *file, JuiEngine *engine, const Applied *applied, JuiBytes paths) {
    bool done = fprintf(file, "digest %016" PRIx64 "\n", engine->frame.digest) > 0;
    done = done && fprintf(file, "applied %u refused %u first %u status %u\n", applied->applied, applied->refused, applied->first_refused,
                           applied->first_status) > 0;
    done = done && fprintf(file, "frame refused %u\n", engine->frame.refused) > 0;
    bool changed = engine->surface < jui_surface_cap && engine->notices[engine->surface].said == jui_said_changed;
    done = done && fprintf(file, "changed %u\n", changed ? 1 : 0) > 0;
    done = done && dump_caret(file, engine) && dump_focus(file, engine);
    done = done && dump_outbox(file, engine) && dump_paths(file, engine, paths) && dump_a11y(file, engine) && dump_rows(file, engine);
    done = done && dump_targets(file, engine) && dump_draws(file, engine) && dump_cuts(file, engine) && runner_nodes(file, engine);
    return done && runner_saved_dump(file);
}
