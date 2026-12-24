#include "parts.h"

enum {
    phase_mask = 3,
    lifts = 3,
    share_shift = 2,
    share_mask = 1023,
    note_shift = 12,
    note_mask = 1048575
};

static SdkNode keeper(SdkNode node) {
    SdkNode mark = sdk_child(node, 0);
    return sdk_kind(mark) == dock_dock_mark ? mark : sdk_node_none;
}

static uint32_t text_of(SdkNode node) {
    return sdk_text_hash(node, dock_dock_layout) * dock_whole + sdk_text_hash(node, dock_dock_revision);
}

static void keep(SdkNode node, uint32_t phase, uint32_t share, uint32_t note) {
    sdk_set_state(keeper(node), phase | share << share_shift | (note & note_mask) << note_shift);
}

static bool ends(SdkNode node, uint32_t phase, uint32_t waited) {
    if (phase == dock_drags) {
        return sdk_pressed(node) == 0 || sdk_focused(node) == 0;
    }
    return phase == dock_asks && (waited >= dock_told_ms || sdk_anchor(keeper(node)) != text_of(node));
}

void dock_grab(SdkNode node, DockLayout *layout) {
    SdkNode mark = keeper(node);
    uint32_t word = sdk_state(mark);
    uint32_t phase = word & phase_mask;
    layout->held_share = word >> share_shift & share_mask;
    layout->note = word >> note_shift;
    layout->waited = phase == dock_asks ? (sdk_now_ms() - layout->note) & note_mask : 0;
    if (ends(node, phase, layout->waited)) {
        sdk_set_state(mark, 0);
        phase = dock_rests;
    }
    phase = phase == lifts ? dock_drags : phase;
    layout->phase = layout->waited >= dock_answer_ms && phase == dock_asks ? dock_unheard : phase;
    if (layout->phase == dock_drags || layout->phase == dock_asks) {
        layout->held = dock_place_of(node, sdk_mark(mark));
        layout->beside = dock_place_of(node, sdk_anchor(mark));
    }
}

void dock_lose(SdkNode node, DockLayout *layout) {
    if (layout->phase == dock_drags && layout->held == dock_nothing) {
        keep(node, dock_asks, 0, sdk_now_ms() - dock_answer_ms);
        sdk_set_anchor(keeper(node), text_of(node));
        layout->phase = dock_unheard;
        layout->waited = dock_answer_ms;
    }
}

static void hold(SdkNode node, const DockLayout *layout, uint32_t bar) {
    uint32_t part = dock_part_of(node, dock_bar_place(layout, bar));
    sdk_set_anchor(keeper(node), dock_part_of(node, dock_first_tab(layout, dock_before(layout, bar))));
    sdk_set_mark(keeper(node), part);
    sdk_set_mark(node, part);
}

static uint32_t reached(const DockLayout *layout, uint32_t bar, SdkPoint point) {
    return dock_along(point, dock_bar_row(layout, bar)) + dock_bar_reach;
}

uint32_t dock_take(SdkNode node, uint32_t place, SdkPoint point) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t bar = dock_bar_of(layout, place);
    if (layout->phase != dock_asks && bar != 0) {
        uint32_t start = dock_along(dock_bar_spot(layout, bar, 0).point, dock_bar_row(layout, bar));
        hold(node, layout, bar);
        keep(node, dock_drags, dock_bar_share(layout, bar), reached(layout, bar, point) - start);
    }
    return 1;
}

uint32_t dock_pull(SdkNode node, SdkPoint point) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t bar = dock_bar_of(layout, layout->held);
    if (layout->phase == dock_drags) {
        uint32_t note = layout->note;
        uint32_t start = reached(layout, bar, point);
        sdk_set_state(keeper(node), 0);
        keep(node, dock_drags, dock_share_at(dock_drawn(node), bar, start - dock_less(note, start)), note);
    }
    return 1;
}

static bool ask(SdkNode node, const DockLayout *layout) {
    uint32_t bar = dock_bar_of(layout, layout->held);
    if (!layout->moved) {
        return false;
    }
    sdk_scratch_clear();
    dock_put("share ", dock_bar_number(layout, bar));
    dock_put(" ", layout->held_share);
    if (sdk_text_byte(node, dock_dock_revision, 0) != sdk_byte_end) {
        dock_put(" at ", 0);
        dock_put_slot(node, dock_dock_revision);
    }
    sdk_set_anchor(keeper(node), text_of(node));
    keep(node, dock_asks, layout->held_share, sdk_now_ms());
    return dock_tell(node);
}

uint32_t dock_drop(SdkNode node, bool inside) {
    uint32_t word = sdk_state(keeper(node));
    if ((word & phase_mask) == dock_drags) {
        sdk_set_state(keeper(node), word | lifts);
    }
    const DockLayout *layout = dock_drawn(node);
    if (layout->phase == dock_drags && !(inside && ask(node, layout))) {
        sdk_set_state(keeper(node), 0);
    }
    return 1;
}

uint32_t dock_step(SdkNode node, uint32_t place, bool back) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t bar = dock_bar_of(layout, place);
    if (layout->held == dock_nothing) {
        hold(node, layout, bar);
        keep(node, lifts, dock_share_beside(layout, bar, back), 0);
        return dock_drop(node, true);
    }
    return 1;
}

SdkSize dock_mark_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return 0;
}

uint32_t dock_mark_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)argument;
    return kind == sdk_event_part ? sdk_mark(node) : 0;
}

static void tell_unheard(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_layer(node);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_caption);
    uint32_t above = (sdk_height(size) - dock_less(line, sdk_height(size))) / dock_halves;
    uint32_t room = sdk_width(size) - padding * dock_halves;
    sdk_rect(point, size, sdk_box_popup);
    sdk_scratch_clear();
    dock_put(sdk_state(node) >> share_shift & share_mask ? "Not moved: no answer" : "Not moved: the page has changed", 0);
    sdk_text_draw_width(node, sdk_ref_scratch, point + sdk_point(padding, above), sdk_style_caption | sdk_text_one_line | room << sdk_text_width_shift);
    sdk_a11y(node, sdk_role_status, sdk_ref_scratch);
    sdk_a11y_state(node, sdk_a11y_live_polite, sdk_slot_count);
}

void dock_mark_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if ((sdk_state(node) & phase_mask) == dock_drags) {
        sdk_focus(node, point, size);
    } else {
        tell_unheard(node, point, size);
    }
}
