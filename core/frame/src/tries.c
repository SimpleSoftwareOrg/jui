#include "context.h"
#include "core/frame/names.h"

uint32_t sdk_missing(SdkNode node) {
    JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t noted = context_node(node) ? marks->values[node] : 0;
    if (noted == 0) {
        return 0;
    }
    if ((marks->asks[node] & (jui_asks_filled | jui_asks_missing)) == 0) {
        uint32_t slot = noted - sdk_value_slot;
        bool filled = sdk_writes(node, slot) == 0 || !context_empty(node, slot, true);
        marks->asks[node] |= filled ? jui_asks_filled : jui_asks_missing;
    }
    bool empty = (marks->asks[node] & jui_asks_missing) != 0;
    return context_quiet(node, empty) || !empty ? 0 : 1;
}

static bool read_by(uint32_t node, uint32_t reader) {
    if (reader == jui_row_none) {
        return true;
    }
    const JuiEngine *engine = context_engine();
    uint32_t noted = engine->frame.marks.values[node];
    JuiBytes path = {0, 0};
    return noted != 0 && context_slot_path(node, noted - sdk_value_slot, &path) && jui_component_reads(&engine->tables, reader, path);
}

static bool sends(const JuiEngine *engine, uint32_t node) {
    return jui_component_event(&engine->tables, engine->frame.row[node]) != 0;
}

static uint32_t asked(const JuiFrame *frame, uint32_t node) {
    return jui_frame_disabled(frame, node) ? 0 : frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
}

static bool walk_area(const JuiEngine *engine, uint32_t area, uint32_t reader, uint32_t how) {
    const JuiFrame *frame = &engine->frame;
    uint32_t senders = how;
    uint32_t asks = 0;
    bool mark = how == jui_try_held;
    for (uint32_t node = area; node < frame->nodes; node++) {
        if (!jui_frame_within(frame, node, area)) {
            continue;
        }
        uint32_t what = asked(frame, node);
        asks |= what;
        senders += how == jui_try_plain && sends(engine, node) ? 1 : 0;
        if (mark && what != 0 && read_by(node, reader)) {
            context_set_local_flag(node, context_flag_wrong, true);
            context_set_local_flag(node, context_flag_emptied, true);
        }
    }
    return senders == 1 && (asks & jui_asks_missing) != 0;
}

bool jui_frame_try(uint32_t node, uint32_t how) {
    if (!context_node(node)) {
        return false;
    }
    JuiEngine *engine = context_engine();
    JuiFrame *frame = &engine->frame;
    uint32_t area = node;
    while (area != 0 && (frame->marks.asks[area] & jui_asks_form) == 0 && jui_frame_overlay_of(frame, area) == jui_overlay_cap) {
        area = frame->parent[area];
    }
    bool form = (frame->marks.asks[area] & jui_asks_form) != 0;
    uint32_t reader = form ? jui_row_none : frame->row[node];
    if (how != jui_try_held && (!form || !sends(engine, node) || !walk_area(engine, area, reader, how))) {
        return false;
    }
    (void)walk_area(engine, area, reader, jui_try_held);
    engine->tried = (JuiTried){{frame->row[area], frame->item[area]}, reader, true};
    return true;
}

void jui_frame_keep_wrong(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    const JuiA11y *entry = frame->a11y_count > 0 ? &frame->a11y[frame->a11y_count - 1] : 0;
    if (entry == 0 || entry->node != node) {
        return;
    }
    uint32_t asks = frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
    bool wrong = (entry->flags & sdk_a11y_invalid) != 0 || asks == jui_asks_missing;
    if (wrong && engine->tried.waits && read_by(node, engine->tried.reader)) {
        frame->marks.asks[node] |= jui_asks_mending;
    }
    if (!context_in_hand(node)) {
        context_wrong(node, entry, wrong);
    }
}
