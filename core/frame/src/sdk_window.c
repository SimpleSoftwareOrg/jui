#include "context.h"
#include "core/frame/scroll.h"
#include "core/frame/window.h"

static const uint8_t range_name[] = "jui.visibleRange";
static const uint8_t key_name[] = "name";
static const uint8_t key_context[] = "context";
static const uint8_t key_path[] = "path";
static const uint8_t key_first[] = "first";
static const uint8_t key_count[] = "count";
static const uint8_t key_length[] = "length";

enum {
    rest_ms = 100,
    missing_half = 2,
    range_members = 4,
    action_members = 2,
    windows_all = (1 << jui_window_cap) - 1,
    windows_waiting = 1 << (jui_window_cap + jui_window_cap)
};

uint32_t jui_frame_list_path(const JuiEngine *engine, uint32_t node, JuiBytes *path) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    if (!jui_children_template(children, &template_slot, path)) {
        return jui_data_none;
    }
    return jui_data_find(&engine->data, engine->frame.context[node], *path);
}

uint32_t jui_frame_list_of(const JuiEngine *engine, uint32_t node) {
    JuiBytes path = {0, 0};
    return jui_frame_list_path(engine, node, &path);
}

static uint32_t report_of(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    uint32_t item = engine->frame.item[node];
    uint32_t live = engine->windows_asked | engine->windows_asked >> jui_window_cap;
    uint32_t spare = jui_window_cap;
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        if (engine->windows[i].row == row && engine->windows[i].item == item) {
            return i;
        }
        spare = spare == jui_window_cap && (live >> i & 1) == 0 ? i : spare;
    }
    if (spare < jui_window_cap) {
        engine->windows[spare] = (JuiWindowReport){row, item, jui_row_none, 0, 0, 0, 0};
    }
    return spare;
}

static void put_text(RecordsProgramWriter *writer, const uint8_t *text, uint32_t length) {
    records_program_text(writer, records_op_string, text, length);
}

static void put_number(RecordsProgramWriter *writer, const uint8_t *key, uint32_t length, uint32_t value) {
    put_text(writer, key, length);
    records_program_number(writer, value);
}

static uint32_t range_payload(JuiEngine *engine, const JuiVisibleRange *seen, JuiBytes path) {
    RecordsProgramWriter *writer = &engine->expr.writer;
    records_program_reset(writer);
    put_text(writer, key_name, sizeof key_name - 1);
    put_text(writer, range_name, sizeof range_name - 1);
    put_text(writer, key_context, sizeof key_context - 1);
    put_text(writer, key_path, sizeof key_path - 1);
    put_text(writer, path.bytes, path.length);
    put_number(writer, key_first, sizeof key_first - 1, seen->first);
    put_number(writer, key_count, sizeof key_count - 1, seen->count);
    put_number(writer, key_length, sizeof key_length - 1, seen->length);
    records_program_emit(writer, records_op_object, range_members, 0);
    records_program_emit(writer, records_op_object, action_members, 0);
    JuiSpace space = jui_frame_payload(engine);
    return records_program_finish(writer, space.bytes, space.capacity);
}

static bool missing(const JuiData *data, uint32_t array, uint32_t row) {
    uint32_t item = jui_data_item(data, array, row);
    return item == jui_data_none || jui_data_kind(data, item) == jui_kind_absent;
}

static bool any_hole(const JuiData *data, uint32_t array, uint32_t first, uint32_t count) {
    bool hole = false;
    for (uint32_t i = first; i < first + count && !hole; i++) {
        hole = missing(data, array, i);
    }
    return hole;
}

static JuiRect grey_line(SdkPoint point, SdkSize size) {
    uint32_t line = context_min(sdk_token(sdk_token_font_size_body), sdk_height(size));
    return (JuiRect){point + sdk_point(0, (sdk_height(size) - line) / missing_half), sdk_size(sdk_width(size) / missing_half, line)};
}

static void grey_draw(const JuiFrame *frame, JuiRect bar) {
    if (!jui_frame_unseen(frame, frame->current, bar)) {
        sdk_rect(bar.point, bar.size, sdk_box_placeholder);
    }
}

static uint32_t mark_busy(JuiEngine *engine, const JuiVisibleRange *seen) {
    uint32_t text = UINT32_MAX;
    for (uint32_t i = 0; i < engine->frame.a11y_rows.count; i++) {
        JuiA11yRow *entry = &engine->frame.a11y_rows.rows[i];
        if (entry->node != seen->node || entry->row - seen->first >= seen->count) {
            continue;
        }
        if (entry->column != 0) {
            text = context_min(text, sdk_left(entry->point));
        } else if (missing(&engine->data, seen->array, entry->row)) {
            entry->flags |= sdk_a11y_busy;
        }
    }
    return text;
}

static void draw_missing(JuiEngine *engine, const JuiVisibleRange *seen) {
    const JuiScroll *rows = jui_frame_rows_at(&engine->frame, jui_frame_place(&engine->frame, seen->node), sdk_axis_vertical);
    uint32_t left = mark_busy(engine, seen) + sdk_token(sdk_token_control_padding);
    if (rows == 0) {
        return;
    }
    JuiRect bar = grey_line(sdk_point(left, sdk_top(rows->rect.point)), sdk_size(sdk_width(rows->rect.size), rows->row));
    for (uint32_t i = 0; i < seen->count; i++) {
        if (missing(&engine->data, seen->array, seen->first + i)) {
            grey_draw(&engine->frame, bar);
        }
        bar.point += sdk_point(0, rows->row);
    }
}

void jui_frame_missing(JuiFrame *frame, uint32_t node) {
    if (frame->index[node] == jui_row_none || frame->context[node] != jui_data_none) {
        return;
    }
    sdk_a11y_state(node, sdk_a11y_busy, sdk_slot_count);
    uint32_t inner = frame->count[node] > 0 ? frame->first[node] : node;
    grey_draw(frame, grey_line(sdk_point(sdk_left(frame->point[inner]), sdk_top(frame->point[node])), frame->size[node]));
    for (uint32_t i = 0; i < frame->count[node]; i++) {
        jui_frame_hide(frame, frame->first[node] + i);
    }
}

__attribute__((noinline)) void jui_frame_wake(JuiEngine *engine, uint64_t due) {
    engine->wake_at = engine->wake_at == 0 || due < engine->wake_at ? due : engine->wake_at;
}

static bool window_asks(JuiEngine *engine, JuiWindowReport *report, const JuiVisibleRange *seen) {
    if (report->seen_first != seen->first || report->seen_count != seen->count) {
        report->seen_first = seen->first;
        report->seen_count = seen->count;
        report->seen_since = engine->clock;
    }
    if (report->first == seen->first && report->count == seen->count) {
        return false;
    }
    uint64_t rested = report->seen_since + rest_ms * jui_us_per_ms;
    if (engine->clock >= rested || !any_hole(&engine->data, seen->array, report->first, report->count)) {
        return true;
    }
    jui_frame_wake(engine, rested);
    return false;
}

bool jui_frame_window_send(JuiEngine *engine, const JuiVisibleRange *seen) {
    uint32_t place = report_of(engine, seen->node);
    engine->windows_asked |= place < jui_window_cap ? 1u << place : windows_waiting;
    if (place == jui_window_cap || !window_asks(engine, &engine->windows[place], seen)) {
        return true;
    }
    JuiBytes path = seen->path;
    bool whole = (path.length > 0 && path.bytes[0] == '/') || context_whole_path(seen->node, path, &path);
    if (!whole || !jui_frame_send(engine, engine->frame.row[seen->node], range_payload(engine, seen, path))) {
        return false;
    }
    engine->windows[place].first = seen->first;
    engine->windows[place].count = seen->count;
    return true;
}

void jui_frame_windows_turn(JuiEngine *engine) {
    uint32_t asked = engine->windows_asked & windows_all;
    if ((engine->windows_asked & windows_waiting) != 0 && asked != windows_all) {
        jui_frame_wake(engine, engine->clock + 1);
    }
    engine->windows_asked = asked << jui_window_cap;
}

void sdk_visible_range(SdkNode node, uint32_t slot, uint32_t first, uint32_t count) {
    JuiEngine *engine = context_engine();
    JuiVisibleRange seen = {node, first, count, 0, 0, {0, 0}};
    if (!context_slot_path(node, slot, &seen.path)) {
        return;
    }
    seen.array = jui_data_find(&engine->data, engine->frame.context[node], seen.path);
    seen.length = jui_data_declared(&engine->data, seen.array);
    if (seen.length == 0 || !any_hole(&engine->data, seen.array, first, count)) {
        return;
    }
    draw_missing(engine, &seen);
    engine->frame.refused += jui_frame_window_send(engine, &seen) ? 0 : 1;
}

uint32_t sdk_modifiers(void) {
    const JuiEngine *engine = context_engine();
    uint32_t held = engine->input_modifiers & (sdk_modifier_shift | sdk_modifier_control | sdk_modifier_alt | sdk_modifier_meta);
    return held | ((held & engine->primary_modifier) != 0 ? sdk_modifier_primary : 0);
}

void sdk_escape_target(SdkNode node) {
    if (context_node(node)) {
        context_engine()->frame.escape_node = node;
    }
}
