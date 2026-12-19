#include "pass.h"

#include "core/frame/motion.h"

static const JuiScroll *dragged_scroll(const JuiEngine *engine) {
    for (uint32_t i = 0; i < engine->frame.scroll_count; i++) {
        if (engine->frame.row[engine->frame.scrolls[i].node] == engine->drag.row) {
            return &engine->frame.scrolls[i];
        }
    }
    return 0;
}

static uint32_t thumb_drift(const JuiEngine *engine, const JuiScroll *scroll, const JuiThumb *thumb) {
    const JuiDrag *drag = &engine->drag;
    int64_t travel = thumb->track - thumb->length;
    int64_t wanted = (int64_t)drag->last - drag->grab - thumb->track_start;
    int64_t expected = wanted < 0 ? 0 : (wanted > travel ? travel : wanted);
    int64_t shown = (int64_t)thumb->start - thumb->track_start;
    int64_t slack = 1 + travel / jui_scroll_limit(scroll);
    int64_t drift = shown > expected ? shown - expected : expected - shown;
    return drift > slack ? jui_unsigned_part(drift) : 0;
}

void rule_thumb(const Pass *pass) {
    const JuiScroll *scroll = pass->engine->drag.thumb ? dragged_scroll(pass->engine) : 0;
    JuiThumb thumb;
    if (scroll == 0 || !jui_scroll_thumb(scroll, &thumb)) {
        return;
    }
    uint32_t drift = thumb_drift(pass->engine, scroll, &thumb);
    if (drift != 0) {
        pass_found(pass, invariant_thumb_under_pointer, scroll->node, drift);
    }
}
