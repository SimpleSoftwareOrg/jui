#include "parts.h"

static const JuiScroll *first_within(const JuiEngine *engine, uint32_t overlay) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (overlay == jui_overlay_cap || jui_frame_owner(frame, frame->scrolls[i].node) == overlay) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

__attribute__((minsize)) static const JuiScroll *keyed_container(const JuiEngine *engine) {
    uint32_t index = parts_focused_target(engine);
    if (index == jui_row_none) {
        return first_within(engine, overlays_top_modal(engine));
    }
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->targets[index].node;
    const JuiScroll *scroll = scroll_around(frame, node);
    uint32_t owner = jui_frame_owner(frame, node);
    scroll = scroll != 0 ? scroll : first_within(engine, owner);
    bool floats = owner < jui_overlay_cap && frame->overlays[owner].layer != sdk_overlay_modal;
    return scroll == 0 && floats ? first_within(engine, overlays_top_modal(engine)) : scroll;
}

static uint32_t key_step(uint32_t key, uint32_t page, bool *back) {
    *back = key == sdk_key_page_up || key == sdk_key_up || key == sdk_key_home;
    switch (key) {
    case sdk_key_page_up:
    case sdk_key_page_down: return page;
    case sdk_key_up:
    case sdk_key_down: return jui_scroll_line;
    case sdk_key_home:
    case sdk_key_end: return UINT32_MAX;
    default: return 0;
    }
}

static uint32_t view_of(const JuiScroll *scroll) {
    return scroll->axis == sdk_axis_horizontal ? sdk_width(scroll->rect.size) : sdk_height(scroll->rect.size);
}

static uint32_t page_of(const JuiScroll *scroll) {
    uint32_t view = view_of(scroll);
    return view > jui_scroll_line ? view - jui_scroll_line : view;
}

static uint32_t rows_after(const JuiToldRows *told, uint32_t from) {
    uint32_t end = from + told->last - told->first;
    return end > told->bottom ? end - told->bottom : 0;
}

static bool pages_told(JuiEngine *engine, uint32_t node, uint32_t count, bool back) {
    const JuiScroll *scroll = jui_frame_rows_at(&engine->frame, jui_frame_place(&engine->frame, node), sdk_axis_vertical);
    JuiToldRows told;
    jui_frame_told_rows(&engine->frame, node, &told);
    if (told.first == 0 || (scroll == 0 && told.first == told.top && told.last == told.bottom)) {
        return false;
    }
    uint32_t whole = told.last - told.first;
    uint32_t step = (whole > 1 ? whole - 1 : 1) * count;
    uint32_t end = told.total > whole ? told.total - whole : 1;
    uint32_t from = back ? told.first - parts_min(step, told.first - 1) : parts_min(told.first + step, end);
    uint32_t rows = back ? told.top - parts_min(from, told.top) : rows_after(&told, from);
    scroll_mark(engine, node);
    engine->drag.told = from;
    uint32_t left = scroll != 0 ? scroll_by(engine, scroll, rows * scroll->row, back) : 0;
    (void)left;
    return true;
}

void scroll_pages(JuiEngine *engine, uint32_t node, uint32_t count, bool back) {
    if (pages_told(engine, node, count, back)) {
        return;
    }
    const JuiScroll *scroll = scroll_around(&engine->frame, node);
    uint32_t left = scroll != 0 ? scroll_by(engine, scroll, page_of(scroll) * count, back) : 0;
    (void)left;
}

void scroll_key(JuiEngine *engine, uint32_t key) {
    const JuiScroll *scroll = keyed_container(engine);
    bool back = false;
    bool taken = key_step(key, 1, &back) == 0;
    for (uint32_t depth = 0; !taken && scroll != 0 && depth < jui_frame_level_cap; depth++) {
        uint32_t step = key_step(key, page_of(scroll), &back);
        taken = scroll_by(engine, scroll, step, back) < step;
        scroll = scroll_outside(&engine->frame, scroll);
    }
    engine->requests |= taken ? 0 : 1u << key;
}
