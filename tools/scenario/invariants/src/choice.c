#include "pass.h"
#include "render/paint/paint.h"

enum {
    round_sides = 2,
    detail_square_radio = 2,
    detail_round_check = 3
};

static bool single_choice(const JuiEngine *engine, uint32_t container) {
    uint32_t mark = jui_frame_selection_of(&engine->frame, container);
    return mark != jui_row_none && (engine->frame.selections[mark].flags & sdk_selection_multiple) == 0;
}

static uint32_t selected_in(const JuiEngine *engine, uint32_t container) {
    const JuiFrame *frame = &engine->frame;
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        bool selected = (frame->a11y[i].flags & sdk_a11y_selected) != 0;
        count += selected && jui_frame_selection_container(engine, frame->a11y[i].node) == container ? 1 : 0;
    }
    return count;
}

static void single_lists(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        bool selected = (frame->a11y[i].flags & sdk_a11y_selected) != 0;
        uint32_t container = selected ? jui_frame_selection_container(pass->engine, node) : jui_row_none;
        if (container == jui_row_none || !single_choice(pass->engine, container)) {
            continue;
        }
        uint32_t count = selected_in(pass->engine, container);
        if (count > 1) {
            pass_found(pass, "single_select", node, count);
        }
    }
}

static uint32_t role_at(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node) {
            return frame->a11y[i].role;
        }
    }
    return sdk_role_none;
}

static uint32_t group_of(const JuiFrame *frame, uint32_t node, uint32_t role) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < jui_frame_level_cap && pass_node(frame, current); depth++) {
        uint32_t parent = frame->parent[current];
        if (role == sdk_role_none || !pass_node(frame, parent) || role_at(frame, parent) == role) {
            return parent;
        }
        current = parent;
    }
    return jui_row_none;
}

typedef struct {
    uint32_t role;
    uint32_t flag;
    uint32_t group_role;
} Exclusive;

static uint32_t marked_in(const JuiFrame *frame, const Exclusive *kind, uint32_t group) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool marked = entry->role == kind->role && (entry->flags & kind->flag) != 0;
        count += marked && group_of(frame, entry->node, kind->group_role) == group ? 1 : 0;
    }
    return count;
}

static void single_marks(const Pass *pass, const Exclusive *kind) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (entry->role != kind->role || (entry->flags & kind->flag) == 0) {
            continue;
        }
        uint32_t count = marked_in(frame, kind, group_of(frame, entry->node, kind->group_role));
        if (count > 1) {
            pass_found(pass, "single_select", entry->node, count);
        }
    }
}

static bool nested_item(const JuiFrame *frame, const JuiA11y *entry, uint32_t node) {
    bool item = entry->role == sdk_role_listitem && (entry->flags & sdk_a11y_has_selected) != 0;
    return item && entry->node != node && pass_node(frame, entry->node) && !jui_frame_hidden(frame, entry->node)
        && pass_encloses(frame, node, entry->node);
}

static JuiRect own_row(const JuiFrame *frame, uint32_t node) {
    JuiRect rect = pass_node_rect(frame, node);
    uint32_t top = sdk_top(rect.point);
    uint32_t bottom = top + sdk_height(rect.size);
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t nested = sdk_top(pass_node_rect(frame, frame->a11y[i].node).point);
        bool below = nested_item(frame, &frame->a11y[i], node) && nested > top && nested < bottom;
        bottom = below ? nested : bottom;
    }
    rect.size = sdk_size(sdk_width(rect.size), bottom - top);
    return rect;
}

static bool painted_selected(const JuiFrame *frame, uint32_t node) {
    JuiRect row = own_row(frame, node);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect rect = {draw->point, draw->size};
        bool box = draw->kind == jui_draw_rect && pass_box(draw) == sdk_box_selection && draw->node == node;
        if (box && pass_holds(rect, row)) {
            return true;
        }
    }
    return false;
}

static void paint_semantics(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool listed = entry->role == sdk_role_listitem && (entry->flags & sdk_a11y_has_selected) != 0;
        if (!listed || !pass_node(frame, entry->node) || jui_frame_hidden(frame, entry->node)) {
            continue;
        }
        bool selected = (entry->flags & sdk_a11y_selected) != 0;
        if (selected != painted_selected(frame, entry->node)) {
            pass_found(pass, "paint_semantics", entry->node, selected ? 1 : 0);
        }
    }
}

static bool mark_drawn(const JuiDraw *draw) {
    uint32_t box = pass_box(draw);
    bool check = box == sdk_box_check_off || box == sdk_box_check_mark || box == sdk_box_check_mixed;
    return draw->kind == jui_draw_rect && (check || box == sdk_box_radio_off || box == sdk_box_radio_on);
}

static bool drawn_round(const JuiDraw *draw) {
    int32_t radius = paint_box_style(draw->style, paint_scale_unit).radii[0];
    JuiRect rect = {draw->point, draw->size};
    return radius * round_sides >= paint_area(&rect, paint_scale_unit).height;
}

static void mark_shape(const Pass *pass, uint32_t node, uint32_t role, JuiRect place) {
    bool radio = role == sdk_role_radio;
    if (!radio && role != sdk_role_checkbox) {
        return;
    }
    for (uint32_t i = 0; i < pass->frame->draw_count; i++) {
        const JuiDraw *draw = &pass->frame->draws[i];
        bool own = draw->node == node && mark_drawn(draw) && pass_holds(place, (JuiRect){draw->point, draw->size});
        if (own && drawn_round(draw) != radio) {
            pass_found(pass, "paint_semantics", node, radio ? detail_square_radio : detail_round_check);
        }
    }
}

static void mark_shapes(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        if (pass_node(frame, node)) {
            mark_shape(pass, node, frame->a11y[i].role, pass_node_rect(frame, node));
        }
    }
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        mark_shape(pass, entry->node, entry->role, (JuiRect){entry->point, entry->size});
    }
}

void rule_choice(const Pass *pass) {
    static const Exclusive tabs = {sdk_role_tab, sdk_a11y_selected, sdk_role_tablist};
    static const Exclusive radios = {sdk_role_radio, sdk_a11y_checked, sdk_role_none};
    single_lists(pass);
    single_marks(pass, &tabs);
    single_marks(pass, &radios);
    paint_semantics(pass);
    mark_shapes(pass);
}
