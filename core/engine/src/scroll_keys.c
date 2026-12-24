#include "parts.h"

static const JuiScroll *keyed_container(const JuiEngine *engine) {
    uint32_t index = parts_focused_target(engine);
    const JuiScroll *scroll = index != jui_row_none ? scroll_around(&engine->frame, engine->frame.targets[index].node) : 0;
    return scroll != 0 || engine->frame.scroll_count == 0 ? scroll : &engine->frame.scrolls[0];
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

static const JuiScroll *outer_of(const JuiEngine *engine, const JuiScroll *scroll) {
    return scroll_around(&engine->frame, engine->frame.parent[scroll->node]);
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
        scroll = outer_of(engine, scroll);
    }
    return true;
}
