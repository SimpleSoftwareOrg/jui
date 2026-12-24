#include "pass.h"

static void variant_keys(const JuiFrame *frame, uint32_t variant, PassKeys *keys) {
    keys->count = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if ((pass_variant(draw) & variant) != 0 && pass_node(frame, draw->node)) {
            pass_keep(keys, frame, draw->node);
        }
    }
}

static void exclusive(const Pass *pass, uint32_t variant, const char *rule) {
    PassKeys keys;
    variant_keys(pass->frame, variant, &keys);
    for (uint32_t i = 0; i < keys.count && keys.count > 1; i++) {
        pass_found(pass, rule, keys.nodes[i], keys.count);
    }
}

static bool counted_before(const JuiFrame *frame, uint32_t index) {
    for (uint32_t i = 0; i < index; i++) {
        if (frame->a11y[i].node == frame->a11y[index].node) {
            return true;
        }
    }
    return false;
}

static bool focused_entry(const JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->a11y[index].node;
    bool same = pass_node(frame, node) && engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node];
    return same && pass_target(frame, node) && !counted_before(frame, index);
}

static void one_focus(const Pass *pass) {
    uint32_t count = 0;
    uint32_t last = jui_row_none;
    for (uint32_t i = 0; i < pass->frame->a11y_count; i++) {
        bool focused = focused_entry(pass->engine, i);
        count += focused ? 1 : 0;
        last = focused ? pass->frame->a11y[i].node : last;
    }
    if (count > 1) {
        pass_found(pass, "focused_exclusive", last, count);
    }
}

static void hover_rows(const Pass *pass) {
    PassKeys keys;
    const JuiFrame *frame = pass->frame;
    variant_keys(frame, sdk_variant_hover, &keys);
    for (uint32_t i = 0; i < keys.count; i++) {
        uint32_t others = 0;
        for (uint32_t j = 0; j < keys.count; j++) {
            others += j != i && frame->row[keys.nodes[j]] == frame->row[keys.nodes[i]] ? 1 : 0;
        }
        bool fingers = (pass->checks->options & invariant_touch) != 0 && !pass->checks->timeline.mouse;
        if (others > 0 || fingers) {
            pass_found(pass, "hover_exclusive", keys.nodes[i], others + 1);
        }
    }
}

void rule_states(const Pass *pass) {
    exclusive(pass, sdk_variant_pressed, "pressed_exclusive");
    exclusive(pass, sdk_variant_focused, "focused_exclusive");
    one_focus(pass);
    hover_rows(pass);
}
