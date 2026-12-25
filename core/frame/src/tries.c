#include "context.h"
#include "core/frame/names.h"

static bool slot_filled(uint32_t node, uint32_t slot) {
    JuiBytes path = {0, 0};
    return !context_slot_path(node, slot, &path) || !context_empty(node, slot, true);
}

static bool paired(const JuiFrame *frame, uint32_t node, uint32_t slot) {
    return (frame->marks.asks[node] & jui_asks_pair) != 0 && slot > 0;
}

static bool check_missing(const JuiFrame *frame, uint32_t node, uint32_t slot) {
    JuiBytes path = {0, 0};
    bool pair = paired(frame, node, slot);
    if (pair && !context_slot_path(node, slot, &path)) {
        return true;
    }
    return slot_filled(node, slot) && (!pair || slot_filled(node, slot - 1));
}

static uint32_t first_asked(const JuiFrame *frame, uint32_t node, uint32_t item, uint32_t required) {
    if (sdk_number(item, required) == 0) {
        return jui_asks_free;
    }
    return check_missing(frame, node, frame->marks.values[node] - sdk_value_slot) ? jui_asks_filled : jui_asks_missing;
}

uint32_t sdk_missing(SdkNode node, SdkNode item, uint32_t required) {
    JuiFrame *frame = &context_engine()->frame;
    JuiMarks *marks = &frame->marks;
    uint32_t noted = context_node(node) && !jui_frame_disabled(frame, node) ? marks->values[node] : 0;
    if (noted == 0) {
        return 0;
    }
    if ((marks->asks[node] & (jui_asks_filled | jui_asks_missing | jui_asks_free)) == 0) {
        marks->asks[node] |= first_asked(frame, node, item, required) & UINT8_MAX;
    }
    if ((marks->asks[node] & jui_asks_free) != 0) {
        return 0;
    }
    bool empty = (marks->asks[node] & jui_asks_missing) != 0;
    return context_quiet(node, empty) || !empty ? 0 : 1;
}

static bool slot_read_by(uint32_t node, uint32_t slot, uint32_t reader) {
    const JuiEngine *engine = context_engine();
    JuiBytes path = {0, 0};
    return context_slot_path(node, slot, &path) && jui_component_reads(&engine->tables, reader, path);
}

static bool read_by(uint32_t node, uint32_t reader) {
    if (reader == jui_row_none) {
        return true;
    }
    const JuiFrame *frame = &context_engine()->frame;
    uint32_t noted = frame->marks.values[node];
    if (noted == 0) {
        return false;
    }
    uint32_t slot = noted - sdk_value_slot;
    return slot_read_by(node, slot, reader) || (paired(frame, node, slot) && slot_read_by(node, slot - 1, reader));
}

static bool sends(const JuiEngine *engine, uint32_t node) {
    return jui_component_event(&engine->tables, engine->frame.row[node]) != 0;
}

static uint32_t asked(const JuiFrame *frame, uint32_t node) {
    return jui_frame_disabled(frame, node) ? 0 : frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
}

static void mark_kept(const uint32_t *kept, uint32_t nodes) {
    for (uint32_t node = 0; node < nodes; node++) {
        if ((kept[node / jui_mark_bits] >> (node % jui_mark_bits) & 1) != 0) {
            context_set_local_flag(node, context_flag_wrong, true);
            context_set_local_flag(node, context_flag_emptied, true);
        }
    }
}

static uint32_t scan_node(const JuiEngine *engine, uint32_t node, uint32_t reader, uint32_t *kept) {
    uint32_t what = asked(&engine->frame, node);
    if (what != 0 && read_by(node, reader)) {
        kept[node / jui_mark_bits] |= 1u << (node % jui_mark_bits);
    }
    return what;
}

static bool walk_area(const JuiEngine *engine, uint32_t area, uint32_t reader, uint32_t how) {
    const JuiFrame *frame = &engine->frame;
    uint32_t senders = how;
    uint32_t asks = 0;
    uint32_t kept[jui_mark_words] = {0};
    for (uint32_t node = area; node < frame->nodes && (how != jui_try_plain || senders <= 1); node++) {
        if (jui_frame_within(frame, node, area)) {
            asks |= scan_node(engine, node, reader, kept);
            senders += how == jui_try_plain && sends(engine, node) ? 1 : 0;
        }
    }
    bool hit = how == jui_try_held || (senders == 1 && (asks & jui_asks_missing) != 0);
    if (hit) {
        mark_kept(kept, frame->nodes);
    }
    return hit;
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
    if ((how != jui_try_held && (!form || !sends(engine, node))) || !walk_area(engine, area, reader, how)) {
        return false;
    }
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
    if (engine->tried.waits && (wrong || jui_frame_hinted_invalid(frame, node)) && read_by(node, engine->tried.reader)) {
        frame->marks.asks[node] |= jui_asks_mending;
    }
    if (!context_in_hand(node)) {
        context_wrong(node, entry, wrong);
    }
}
