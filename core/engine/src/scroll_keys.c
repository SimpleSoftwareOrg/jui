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

static const JuiScroll *keyed_container(const JuiEngine *engine) {
    uint32_t index = parts_focused_target(engine);
    if (index == jui_row_none) {
        return first_within(engine, overlays_top_modal(engine));
    }
    uint32_t node = engine->frame.targets[index].node;
    const JuiScroll *scroll = scroll_around(&engine->frame, node);
    return scroll != 0 ? scroll : first_within(engine, jui_frame_owner(&engine->frame, node));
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

void scroll_pages(JuiEngine *engine, uint32_t node, uint32_t count, bool back) {
    const JuiScroll *scroll = scroll_around(&engine->frame, node);
    uint32_t left = scroll != 0 ? scroll_by(engine, scroll, page_of(scroll) * count, back) : 0;
    (void)left;
}

bool scroll_key(JuiEngine *engine, uint32_t key) {
    const JuiScroll *scroll = keyed_container(engine);
    bool back = false;
    if (scroll == 0 || key_step(key, page_of(scroll), &back) == 0) {
        return false;
    }
    bool moved = false;
    for (uint32_t depth = 0; !moved && scroll != 0 && depth < jui_frame_level_cap; depth++) {
        uint32_t step = key_step(key, page_of(scroll), &back);
        moved = scroll_by(engine, scroll, step, back) < step;
        scroll = scroll_outside(&engine->frame, scroll);
    }
    return true;
}
