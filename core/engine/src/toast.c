#include "parts.h"

#include "core/frame/panels.h"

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

static Extent around(Extent extent, JuiRect rect) {
    Extent grown = {parts_min(extent.left, sdk_left(rect.point)), parts_min(extent.top, sdk_top(rect.point)),
                    more(extent.right, sdk_left(rect.point) + sdk_width(rect.size)),
                    more(extent.bottom, sdk_top(rect.point) + sdk_height(rect.size))};
    return grown;
}

static Extent content_of(const JuiFrame *frame, uint32_t overlay) {
    Extent extent = {UINT32_MAX, UINT32_MAX, 0, 0};
    for (uint32_t node = frame->overlays[overlay].node + 1; node < frame->nodes; node++) {
        bool leaf = frame->count[node] == 0 && !jui_frame_hidden(frame, node);
        if (leaf && jui_frame_owner(frame, node) == overlay) {
            extent = around(extent, (JuiRect){frame->point[node], frame->size[node]});
        }
    }
    for (uint32_t i = frame->overlays[overlay].first_target; i < frame->target_count; i++) {
        if (jui_frame_owner(frame, frame->targets[i].node) == overlay) {
            extent = around(extent, frame->targets[i].rect);
        }
    }
    return extent;
}

static Extent taken_by(const JuiEngine *engine, uint32_t overlay) {
    Extent content = content_of(&engine->frame, overlay);
    JuiRect box;
    if (!jui_frame_overlay_rect(&engine->frame, overlay, &box)) {
        return content;
    }
    Extent panel = around((Extent){UINT32_MAX, UINT32_MAX, 0, 0}, box);
    panel.bottom = panel.bottom < sdk_height(engine->viewport) ? panel.bottom : content.bottom;
    return panel;
}

static SdkSize room_beside(const JuiEngine *engine, SdkSize card, Extent taken) {
    uint32_t width = sdk_width(engine->viewport);
    uint32_t height = sdk_height(engine->viewport);
    uint32_t margin = sdk_token(sdk_token_padding);
    uint32_t need = sdk_height(card) + margin;
    uint32_t left = width > sdk_width(card) ? (width - sdk_width(card)) / halves : 0;
    bool clear = taken.right <= left || taken.left >= left + sdk_width(card);
    if (clear || taken.bottom + need <= height) {
        return engine->viewport;
    }
    if (taken.left >= sdk_width(card) + margin) {
        return sdk_size(taken.left, height);
    }
    return taken.top >= need ? sdk_size(width, taken.top) : 0;
}

SdkSize overlays_toast_room(JuiEngine *engine, uint32_t node) {
    for (uint32_t i = 0; i < engine->frame.overlay_count; i++) {
        jui_frame_overlay_fit(engine, i);
    }
    uint32_t modal = overlays_top_modal(engine);
    if (modal == jui_overlay_cap) {
        return engine->viewport;
    }
    return room_beside(engine, engine->frame.size[node], taken_by(engine, modal));
}
