#include "context.h"
#include "core/frame/names.h"
#include "rt/conv.h"

static bool slot_pair(const JuiFrame *frame, uint32_t node, uint32_t slot) {
    return (frame->marks.asks[node] & jui_asks_pair) != 0 && slot > 0;
}

static bool check_missing(const JuiFrame *frame, uint32_t node, uint32_t slot) {
    uint32_t last = slot_pair(frame, node, slot) ? slot - 1 : slot;
    for (uint32_t current = slot; current != last - 1; current--) {
        JuiBytes path = {0, 0};
        if (!context_slot_path(node, current, &path)) {
            return true;
        }
        if (context_empty(node, current, true)) {
            return false;
        }
    }
    return true;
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
    uint32_t asks = marks->asks[node];
    if ((asks & (jui_asks_filled | jui_asks_missing | jui_asks_free)) == 0) {
        asks |= first_asked(frame, node, item, required);
        marks->asks[node] = conv_low_u8(asks);
    }
    if ((asks & jui_asks_free) != 0) {
        return 0;
    }
    bool empty = (asks & jui_asks_missing) != 0;
    return context_quiet(node, empty) || !empty ? 0 : 1;
}

static bool read_by(const JuiEngine *engine, uint32_t node, uint32_t reader) {
    if (reader == jui_row_none) {
        return true;
    }
    const JuiFrame *frame = &engine->frame;
    uint32_t noted = frame->marks.values[node];
    if (noted == 0) {
        return false;
    }
    uint32_t slot = noted - sdk_value_slot;
    uint32_t last = slot_pair(frame, node, slot) ? slot - 1 : slot;
    for (uint32_t current = slot; current != last - 1; current--) {
        JuiBytes path = {0, 0};
        if (context_slot_path(node, current, &path) && jui_component_reads(&engine->tables, reader, path)) {
            return true;
        }
    }
    return false;
}

static bool sends(const JuiEngine *engine, uint32_t node) {
    return jui_component_event(&engine->tables, engine->frame.row[node]) != 0;
}

static uint32_t asked(const JuiFrame *frame, uint32_t node) {
    return jui_frame_disabled(frame, node) ? 0 : frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
}

static void mark_node(const JuiEngine *engine, uint32_t node, uint32_t reader, uint32_t what) {
    if (what != 0 && read_by(engine, node, reader)) {
        context_set_local_flags(node, (1u << context_flag_wrong) | (1u << context_flag_emptied), true);
    }
}

static uint32_t scan_senders(const JuiEngine *engine, uint32_t node, uint32_t how) {
    return how == jui_try_plain && sends(engine, node) ? 1 : 0;
}

enum { area_passes = 2 };

static bool scan_pass(const JuiEngine *engine, uint32_t area, uint32_t reader, uint32_t how) {
    const JuiFrame *frame = &engine->frame;
    uint32_t senders = how;
    uint32_t asks = 0;
    bool mark = how == jui_try_held;
    for (uint32_t node = area; node < frame->nodes; node++) {
        if (!jui_frame_within(frame, node, area)) {
            continue;
        }
        uint32_t what = asked(frame, node);
        if (mark) {
            mark_node(engine, node, reader, what);
            continue;
        }
        asks |= what;
        senders += scan_senders(engine, node, how);
    }
    return mark || (senders == 1 && (asks & jui_asks_missing) != 0);
}

static bool walk_area(const JuiEngine *engine, uint32_t area, uint32_t reader, uint32_t how) {
    for (uint32_t pass = how == jui_try_held ? 1 : 0; pass < area_passes; pass++) {
        if (!scan_pass(engine, area, reader, pass == 0 ? how : jui_try_held)) {
            return false;
        }
    }
    return true;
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
    engine->tried = (JuiTried){{frame->row[area], frame->item[area]}, reader, true, context_told_again(&engine->told)};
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
    bool tried = engine->tried.waits && (wrong || jui_frame_hinted_invalid(frame, node)) && read_by(engine, node, engine->tried.reader);
    if (tried) {
        frame->marks.asks[node] |= jui_asks_mending;
        context_told_count(node, entry);
    }
    if (!context_in_hand(node)) {
        context_wrong(node, entry, wrong, tried);
    }
}
