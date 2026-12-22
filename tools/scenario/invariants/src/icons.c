#include "pass.h"

enum {
    icon_floor = 12,
    icon_shift = 16,
    icon_mask = 65535
};

static bool small_icon(const JuiDraw *draw) {
    uint32_t width = sdk_width(draw->size);
    uint32_t height = sdk_height(draw->size);
    bool drawn = draw->kind == jui_draw_icon && width > 0 && height > 0;
    return drawn && (width < icon_floor || height < icon_floor);
}

void rule_icons(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (small_icon(draw) && pass_node(frame, draw->node) && !jui_frame_hidden(frame, draw->node)) {
            uint32_t detail = (sdk_width(draw->size) & icon_mask) << icon_shift | (sdk_height(draw->size) & icon_mask);
            pass_found(pass, invariant_icon_readable, draw->node, detail);
        }
    }
}
