#include "pass.h"

enum {
    look_mask = 255
};

void rule_lifted(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *overlay = &frame->overlays[i];
        uint32_t look = overlay->box_style & look_mask;
        bool panel = overlay->layer == sdk_overlay_anchored && overlay->boxed != 0;
        if (panel && look != sdk_box_popup && pass_node(frame, overlay->caller)) {
            pass_found(pass, invariant_overlay_separated, overlay->caller, look);
        }
    }
}
