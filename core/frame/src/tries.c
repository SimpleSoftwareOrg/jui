#include "context.h"
#include "core/frame/names.h"

void context_asks(uint32_t node, uint32_t what) {
    if (context_node(node)) {
        context_engine()->frame.marks.asks[node] |= what & UINT8_MAX;
    }
}

static uint32_t held_by(uint32_t node, uint32_t slot) {
    if (sdk_writes(node, slot) == 0) {
        return jui_asks_filled;
    }
    JuiValue value = context_eval(node, slot);
    return value.type == jui_type_number || !context_nothing(value) ? jui_asks_filled : jui_asks_missing;
}

uint32_t sdk_missing(SdkNode node) {
    const JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t noted = context_node(node) ? marks->values[node] : 0;
    if (noted == 0) {
        return 0;
    }
    if ((marks->asks[node] & (jui_asks_filled | jui_asks_missing)) == 0) {
        context_asks(node, held_by(node, noted - sdk_value_slot));
    }
    bool empty = (marks->asks[node] & jui_asks_missing) != 0;
    return context_quiet(node, empty) || !empty ? 0 : 1;
}

static uint32_t area_around(const JuiFrame *frame, uint32_t node) {
    while (node != 0 && (frame->marks.asks[node] & jui_asks_form) == 0 && jui_frame_overlay_of(frame, node) == jui_overlay_cap) {
        node = frame->parent[node];
    }
    return node;
}

static bool sends(const JuiEngine *engine, uint32_t node) {
    return jui_component_event(&engine->tables, engine->frame.row[node]) != 0;
}

static uint32_t asked(const JuiFrame *frame, uint32_t node) {
    return jui_frame_disabled(frame, node) ? 0 : frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
}

static bool lacks(const JuiEngine *engine, uint32_t area, bool main) {
    uint32_t senders = main ? 1 : 0;
    uint32_t asks = 0;
    for (uint32_t node = area; node < engine->frame.nodes; node++) {
        if (jui_frame_within(&engine->frame, node, area)) {
            asks |= asked(&engine->frame, node);
            senders += !main && sends(engine, node) ? 1 : 0;
        }
    }
    return senders == 1 && (asks & jui_asks_missing) != 0;
}

static void judge(const JuiEngine *engine, uint32_t area, uint32_t reader) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t node = area; node < frame->nodes; node++) {
        if (asked(frame, node) != 0 && jui_frame_within(frame, node, area) && context_read_by(node, reader)) {
            context_set_local_flag(node, context_flag_wrong, true);
            context_set_local_flag(node, context_flag_emptied, true);
        }
    }
}

uint32_t sdk_try(SdkNode node, uint32_t how) {
    if (!context_node(node)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t area = area_around(&engine->frame, node);
    bool form = (engine->frame.marks.asks[area] & jui_asks_form) != 0;
    if (how != sdk_try_held && !(form && sends(engine, node) && lacks(engine, area, how == sdk_try_sends))) {
        return 0;
    }
    uint32_t reader = form ? jui_row_none : engine->frame.row[node];
    judge(engine, area, reader);
    engine->tried = (JuiTried){{engine->frame.row[area], engine->frame.item[area]}, reader, true};
    return 1;
}

void jui_frame_keep_wrong(JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    const JuiA11y *entry = frame->a11y_count > 0 ? &frame->a11y[frame->a11y_count - 1] : 0;
    if (entry == 0 || entry->node != node) {
        return;
    }
    uint32_t asks = frame->marks.asks[node] & (jui_asks_quiet | jui_asks_missing);
    bool wrong = (entry->flags & sdk_a11y_invalid) != 0 || asks == jui_asks_missing;
    context_asks(node, wrong && context_read_by(node, engine->tried.reader) ? jui_asks_mending : 0);
    if (!context_in_hand(node)) {
        context_wrong(node, entry, wrong);
    }
}
