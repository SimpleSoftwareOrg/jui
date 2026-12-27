#include "core/frame/panels.h"
#include "parts.h"

enum {
    halves = 2
};

static uint32_t opened_at(const JuiFrame *frame, uint32_t pane, uint32_t height) {
    uint32_t child = frame->shows;
    if (child >= frame->nodes || frame->parent[child] != pane) {
        return 0;
    }
    uint32_t middle = sdk_top(frame->point[child]) - sdk_top(frame->point[pane]) + sdk_height(frame->size[child]) / halves;
    return middle - parts_min(middle, height / halves);
}

static void cut(JuiEngine *engine, uint32_t node, const JuiOverlay *lifted, bool leaf) {
    JuiFrame *frame = &engine->frame;
    const JuiAnchor *kept = jui_frame_anchor(engine, node);
    if (kept->key == 0 && kept->mean == 0) {
        JuiAnchor opened = {0, 0, 0, 1};
        jui_frame_keep_scroll(engine, node, opened_at(frame, node, sdk_height(lifted->box.size)), &opened);
    }
    sdk_clip(node, lifted->box.point, lifted->box.size);
    JuiScroll *scroll = jui_frame_scroll_register(engine, node, lifted->box, sdk_axis_vertical);
    if (scroll != 0 && leaf) {
        scroll->whole = 1;
    }
    frame->size[node] = lifted->box.size;
}

__attribute__((minsize)) bool pane_paint(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (!jui_frame_is_pane(frame, node)) {
        return false;
    }
    uint32_t overlay = jui_frame_overlay_of(frame, node), leaf = frame->count[node] == 0;
    if (overlay == jui_overlay_cap) {
        jui_frame_keep_scroll(engine, node, 0, &(JuiAnchor){0, 0, 0, 0});
        return true;
    }
    SdkSize full = frame->size[node];
    if (frame->overlays[overlay].boxed != 0 && frame->overlays[overlay].box.size != full) {
        cut(engine, node, &frame->overlays[overlay], leaf != 0);
    }
    if (leaf != 0) {
        frame->clip[node] = frame->inner[node];
        (void)parts_paint(engine, node, frame->point[node], full);
    }
    return true;
}
