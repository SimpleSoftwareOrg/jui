#include "parts.h"

#include "core/frame/panels.h"
#include "core/frame/scroll.h"

enum {
    halves = 2
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
} Extent;

static uint32_t more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static void around(Extent *extent, JuiRect rect) {
    extent->left = parts_min(extent->left, sdk_left(rect.point));
    extent->top = parts_min(extent->top, sdk_top(rect.point));
    extent->right = more(extent->right, sdk_left(rect.point) + sdk_width(rect.size));
    extent->bottom = more(extent->bottom, sdk_top(rect.point) + sdk_height(rect.size));
}

static void content_of(const JuiFrame *frame, uint32_t overlay, Extent *extent) {
    *extent = (Extent){UINT32_MAX, UINT32_MAX, 0, 0};
    for (uint32_t node = frame->overlays[overlay].node + 1; node < frame->nodes; node++) {
        bool leaf = frame->count[node] == 0 && !jui_frame_hidden(frame, node);
        if (leaf && jui_frame_owner(frame, node) == overlay) {
            around(extent, (JuiRect){frame->point[node], frame->size[node]});
        }
    }
    for (uint32_t i = frame->overlays[overlay].first_target; i < frame->target_count; i++) {
        if (jui_frame_owner(frame, frame->targets[i].node) == overlay) {
            around(extent, frame->targets[i].rect);
        }
    }
}

static void taken_by(const JuiEngine *engine, uint32_t overlay, Extent *panel) {
    Extent content;
    content_of(&engine->frame, overlay, &content);
    JuiRect box;
    if (!jui_frame_overlay_rect(&engine->frame, overlay, &box)) {
        *panel = content;
        return;
    }
    *panel = (Extent){UINT32_MAX, UINT32_MAX, 0, 0};
    around(panel, box);
    panel->bottom = panel->bottom < sdk_height(engine->viewport) ? panel->bottom : content.bottom;
}

static SdkSize room_beside(const JuiEngine *engine, SdkSize card, const Extent *taken) {
    uint32_t width = sdk_width(engine->viewport);
    uint32_t height = sdk_height(engine->viewport);
    uint32_t margin = sdk_token(sdk_token_padding);
    uint32_t need = sdk_height(card) + margin;
    uint32_t left = width > sdk_width(card) ? (width - sdk_width(card)) / halves : 0;
    bool clear = taken->right <= left || taken->left >= left + sdk_width(card);
    if (clear || taken->bottom + need <= height) {
        return engine->viewport;
    }
    if (taken->left >= sdk_width(card) + margin) {
        return sdk_size(taken->left, height);
    }
    return taken->top >= need ? sdk_size(width, taken->top) : 0;
}

static bool stays(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        bool moves = frame->scrolls[i].axis == sdk_axis_vertical && jui_scroll_limit(&frame->scrolls[i]) > 0;
        if (moves && jui_frame_within(frame, node, frame->scrolls[i].node)) {
            return false;
        }
    }
    return jui_frame_owner(frame, node) == jui_overlay_cap;
}

static bool lies_under(const JuiEngine *engine, uint32_t target, SdkSize card, uint32_t floor) {
    JuiRect box = engine->frame.targets[target].rect;
    uint32_t width = sdk_width(engine->viewport);
    uint32_t across = sdk_left(box.point) * halves + sdk_width(box.size);
    uint32_t down = sdk_top(box.point) + sdk_height(box.size) / halves;
    uint32_t aside = across > width ? across - width : width - across;
    bool under = aside <= sdk_width(card) && down < floor && down + sdk_height(card) + sdk_token(sdk_token_padding) >= floor;
    return under && stays(&engine->frame, engine->frame.targets[target].node);
}

static uint32_t lift_once(const JuiEngine *engine, SdkSize card, uint32_t floor) {
    for (uint32_t i = 0; i < engine->frame.target_count; i++) {
        if (lies_under(engine, i, card, floor)) {
            return sdk_top(engine->frame.targets[i].rect.point);
        }
    }
    return floor;
}

static uint32_t lift_over_bars(const JuiEngine *engine, SdkSize card) {
    uint32_t height = sdk_height(engine->viewport);
    uint32_t floor = height;
    uint32_t before = 0;
    while (floor != before && floor > height / halves) {
        before = floor;
        floor = lift_once(engine, card, floor);
    }
    return floor > height / halves ? height - floor : 0;
}

static SdkSize room_kept(const JuiEngine *engine, uint32_t node) {
    if (sdk_mark(node) == 0) {
        sdk_set_mark(node, lift_over_bars(engine, engine->frame.size[node]) + 1);
    }
    uint32_t height = sdk_height(engine->viewport);
    uint32_t room = height - parts_min(sdk_mark(node) - 1, height);
    return sdk_size(sdk_width(engine->viewport), room);
}

SdkSize overlays_toast_room(JuiEngine *engine, uint32_t node) {
    for (uint32_t i = 0; i < engine->frame.overlay_count; i++) {
        jui_frame_overlay_fit(engine, i);
    }
    uint32_t modal = overlays_top_modal(engine);
    if (modal == jui_overlay_cap) {
        return room_kept(engine, node);
    }
    Extent taken;
    taken_by(engine, modal, &taken);
    return room_beside(engine, engine->frame.size[node], &taken);
}
