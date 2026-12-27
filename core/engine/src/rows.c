#include "parts.h"

enum { halves = 2 };

__attribute__((minsize)) const JuiScroll *rows_under(const JuiFrame *frame, SdkPoint point, const JuiScroll *around) {
    uint32_t stop = around != 0 ? around->node : jui_row_none;
    uint32_t node = parts_node_at(frame, point);
    for (uint32_t depth = 0; node < frame->nodes && node != stop && depth < jui_frame_level_cap; depth++) {
        const JuiScroll *rows = jui_frame_rows_at(frame, jui_frame_place(frame, node), sdk_axis_vertical);
        if (rows != 0 && rows->node == node) {
            return rows;
        }
        node = frame->parent[node];
    }
    return around;
}

bool rows_open(const JuiScroll *scroll, bool back) {
    return scroll != 0 && (scroll->row == 0 || (back ? scroll->offset > 0 : scroll->offset < jui_scroll_limit(scroll)));
}

static int64_t bounded(int64_t place, int64_t limit) {
    return place < 0 ? 0 : (place > limit ? limit : place);
}

static void rows_to(JuiEngine *engine, const JuiScroll *scroll, int64_t place) {
    uint32_t row = scroll->row;
    uint32_t held = jui_unsigned_part(bounded(place, jui_scroll_limit(scroll)));
    uint32_t first = (held + row / halves) / row;
    uint32_t axis = scroll->axis;
    engine->drag.rest = jui_signed_part(place - (int64_t)first * row);
    for (uint32_t i = 0; i < engine->frame.rows_count; i++) {
        JuiScroll *own = jui_frame_rows(&engine->frame, i);
        if (own->node == scroll->node && own->axis == axis && own->offset != first * row) {
            own->offset = first * row;
            (void)parts_event(engine, own->node, axis == sdk_axis_horizontal ? sdk_event_across : sdk_event_rows, first);
        }
    }
}

void rows_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t offset) {
    rows_to(engine, scroll, offset);
}

void rows_follow(JuiEngine *engine, const JuiScroll *scroll, int64_t way) {
    rows_to(engine, scroll, (int64_t)scroll->offset + engine->drag.rest + way);
}

uint32_t rows_by(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back) {
    int64_t limit = jui_scroll_limit(scroll);
    int64_t from = bounded((int64_t)scroll->offset + engine->drag.rest, limit);
    int64_t wanted = back ? from - delta : from + delta;
    int64_t place = bounded(wanted, limit);
    rows_to(engine, scroll, place);
    return jui_unsigned_part(wanted > place ? wanted - place : place - wanted);
}
