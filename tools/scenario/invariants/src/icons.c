#include "core/host/host.h"
#include "pass.h"

enum {
    icon_floor = 12,
    icon_shift = 16,
    icon_mask = 65535
};

static uint32_t floor_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_text && draw->node == node && (draw->style & sdk_pack_mask) == sdk_style_badge) {
            uint32_t letters = jui_host_token(sdk_token_font_size_caption);
            return letters > icon_floor ? letters : icon_floor;
        }
    }
    return icon_floor;
}

static bool small_icon(const JuiFrame *frame, const JuiDraw *draw) {
    uint32_t width = sdk_width(draw->size);
    uint32_t height = sdk_height(draw->size);
    bool drawn = draw->kind == jui_draw_icon && width > 0 && height > 0;
    uint32_t least = drawn ? floor_of(frame, draw->node) : 0;
    return width < least || height < least;
}

void rule_icons(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (small_icon(frame, draw) && pass_node(frame, draw->node) && !jui_frame_hidden(frame, draw->node)) {
            uint32_t detail = (sdk_width(draw->size) & icon_mask) << icon_shift | (sdk_height(draw->size) & icon_mask);
            pass_found(pass, "icon_readable", draw->node, detail);
        }
    }
}
