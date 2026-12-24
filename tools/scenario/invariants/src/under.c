#include "pass.h"

static bool touched(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiDrag *drag = &engine->drag;
    bool held = (drag->thumb || drag->dragging) && jui_frame_stands(&engine->frame, scroll->node, drag->place);
    return held || jui_frame_stands(&engine->frame, scroll->node, drag->bar);
}

static JuiRect strip_of(const JuiFrame *frame, const JuiScroll *scroll, uint32_t room) {
    JuiRect box = pass_shown(frame, scroll->node, scroll->rect);
    uint32_t width = sdk_width(box.size);
    uint32_t height = sdk_height(box.size);
    bool sideways = scroll->axis == sdk_axis_horizontal;
    uint32_t along = sideways ? width : (width < room ? width : room);
    uint32_t down = sideways ? (height < room ? height : room) : height;
    JuiRect strip = {sdk_point(sdk_left(box.point) + width - along, sdk_top(box.point) + height - down), sdk_size(along, down)};
    return strip;
}

static uint32_t reach_into(const Pass *pass, const JuiScroll *scroll, uint32_t node, JuiRect rect) {
    const JuiFrame *frame = pass->frame;
    JuiRect strip = strip_of(frame, scroll, jui_scroll_bar_room(pass->engine));
    JuiRect shown = pass_seen(frame, node, pass_shown(frame, node, rect));
    if (sdk_width(shown.size) == 0 || sdk_height(shown.size) == 0 || !pass_meets(shown, strip)) {
        return 0;
    }
    bool sideways = scroll->axis == sdk_axis_horizontal;
    uint32_t end = sideways ? sdk_top(shown.point) + sdk_height(shown.size) : sdk_left(shown.point) + sdk_width(shown.size);
    return end - (sideways ? sdk_top(strip.point) : sdk_left(strip.point));
}

static bool inside(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node) {
    return node != scroll->node && pass_node(frame, node) && pass_encloses(frame, scroll->node, node) && !jui_frame_hidden(frame, node) &&
           jui_frame_owner(frame, node) == jui_frame_owner(frame, scroll->node);
}

static uint32_t text_over(const Pass *pass, const JuiScroll *scroll, const JuiDraw *draw) {
    const JuiFrame *frame = pass->frame;
    bool own = draw->node == scroll->node && pass_words(draw);
    if (draw->kind == jui_draw_rect || !(own || inside(frame, scroll, draw->node))) {
        return 0;
    }
    return reach_into(pass, scroll, draw->node, pass_text_seen(frame, draw));
}

static void judge(const Pass *pass, const JuiScroll *scroll) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        const JuiScroll *own = jui_frame_scroll_of(frame, node);
        JuiRect box = own != 0 ? own->rect : pass_node_rect(frame, node);
        uint32_t over = inside(frame, scroll, node) ? reach_into(pass, scroll, node, box) : 0;
        if (over != 0) {
            pass_found(pass, "under_scroll_bar", node, over);
        }
    }
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        uint32_t over = text_over(pass, scroll, draw);
        if (over != 0) {
            pass_found(pass, "under_scroll_bar", draw->node, over);
        }
    }
}

void rule_under_bar(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < jui_frame_bars(frame); i++) {
        const JuiScroll *scroll = jui_frame_bar(frame, i);
        if (jui_scroll_bar_room(pass->engine) != 0 && jui_scroll_limit(scroll) > 0 && !touched(pass->engine, scroll)) {
            judge(pass, scroll);
        }
    }
}
