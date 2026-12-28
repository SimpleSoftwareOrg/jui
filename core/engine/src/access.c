#include "core/frame/identity.h"
#include "parts.h"

enum {
    halves = 2,
    repeat_cap = 100
};

typedef struct {
    uint32_t node;
    uint32_t row;
    uint32_t item;
    uint32_t line;
    uint32_t column;
    uint32_t role;
    uint32_t flags;
    JuiRect rect;
} Place;

static bool same_pair(const Place *one, const Place *other) {
    return one->row == other->row && one->item == other->item;
}

static uint32_t noted(Place *place, uint32_t found, const Place *next) {
    if (found > 0 && place->node == next->node && place->line == next->line && place->column == next->column) {
        return found;
    }
    *place = *next;
    return found + 1;
}

static void place_on(const JuiFrame *frame, uint32_t node, Place *place) {
    JuiRect rect = {frame->point[node], frame->size[node]};
    *place = (Place){node, frame->row[node], frame->item[node], jui_row_none, jui_row_none, place->role, place->flags, rect};
}

static void place_in_row(const JuiFrame *frame, const JuiA11yRow *entry, Place *place) {
    place->role = entry->role;
    place->flags = entry->flags;
    place_on(frame, entry->node, place);
    place->line = entry->row;
    place->column = entry->column;
    place->rect = (JuiRect){entry->point, entry->size};
}

__attribute__((minsize)) static bool place_of(const JuiFrame *frame, uint32_t identity, Place *place) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (jui_frame_identity(frame, entry->node) == identity) {
            Place next = {.role = entry->role, .flags = entry->flags};
            place_on(frame, entry->node, &next);
            found = noted(place, found, &next);
        }
    }
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        if (jui_frame_row_identity(frame, entry) == identity) {
            Place next;
            place_in_row(frame, entry, &next);
            found = noted(place, found, &next);
        }
    }
    return found == 1;
}

static uint32_t flags_on(const JuiFrame *frame, uint32_t node) {
    uint32_t flags = jui_frame_disabled(frame, node) ? sdk_a11y_disabled : 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        flags |= frame->a11y[i].node == node ? frame->a11y[i].flags : 0;
    }
    return jui_frame_hidden(frame, node) ? sdk_a11y_hidden : flags;
}

static uint32_t target_on(const JuiFrame *frame, uint32_t node) {
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = frame->target_count; i > floor; i--) {
        if (frame->targets[i - 1].node == node) {
            return i - 1;
        }
    }
    return jui_row_none;
}

static uint32_t target_around(const JuiFrame *frame, const Place *place) {
    uint32_t closed = place->line != jui_row_none ? sdk_a11y_disabled | sdk_a11y_hidden : sdk_a11y_hidden;
    uint32_t node = (place->flags & closed) == 0 ? place->node : jui_row_none;
    while (node < frame->nodes) {
        uint32_t flags = flags_on(frame, node);
        if ((flags & sdk_a11y_hidden) != 0) {
            return jui_row_none;
        }
        uint32_t index = target_on(frame, node);
        if (index != jui_row_none) {
            uint32_t first = parts_target_of(frame, frame->targets[index].row, frame->targets[index].item);
            return frame->targets[first].node == node ? index : jui_row_none;
        }
        bool goes_on = (flags & sdk_a11y_disabled) == 0 && jui_frame_overlay_of(frame, node) == jui_overlay_cap;
        node = goes_on ? frame->parent[node] : jui_row_none;
    }
    return jui_row_none;
}

static uint32_t moved(uint32_t start, uint32_t length, int32_t shift) {
    int64_t place = (int64_t)start + length / halves - shift;
    return place > 0 ? jui_unsigned_part(place) : 0;
}

static SdkPoint centre_of(const JuiFrame *frame, const Place *place) {
    JuiShift shift = jui_frame_content_shift(frame, place->node);
    return sdk_point(moved(sdk_left(place->rect.point), sdk_width(place->rect.size), shift.across),
                     moved(sdk_top(place->rect.point), sdk_height(place->rect.size), shift.down));
}

static bool one_part(uint32_t role) {
    switch (role) {
    case sdk_role_group:
    case sdk_role_grid:
    case sdk_role_radiogroup:
    case sdk_role_tablist:
    case sdk_role_slider:
    case sdk_role_image:
    case sdk_role_status:
    case sdk_role_alert: return false;
    default: return true;
    }
}

static uint32_t role_on(const JuiFrame *frame, const Place *place, uint32_t node) {
    if (place->node == node) {
        return place->role;
    }
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node) {
            return frame->a11y[i].role;
        }
    }
    return sdk_role_button;
}

static uint32_t count_of(const RecordsA11yAction *record) {
    return record->argument > 0 ? parts_min(record->argument, repeat_cap) : 1;
}

static void step(JuiEngine *engine, const Place *place, uint32_t key, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint32_t used = parts_event(engine, place->node, sdk_event_key, key);
        (void)used;
    }
}

static void clear_value(JuiEngine *engine) {
    frame_now(engine);
    engine->input_unsettled = true;
    uint32_t index = parts_focused_target(engine);
    if (index != jui_row_none && jui_frame_editor_at(engine, engine->frame.targets[index].node)) {
        input_key(engine, sdk_key_backspace);
    }
}

static void press_shown(JuiEngine *engine, const Place *place, uint32_t identity) {
    scroll_reveal_rect(engine, place->node, place->rect);
    frame_now(engine);
    engine->input_unsettled = true;
    Place shown;
    bool found = place_of(&engine->frame, identity, &shown) && same_pair(&shown, place);
    uint32_t index = found ? target_around(&engine->frame, &shown) : jui_row_none;
    if (index != jui_row_none) {
        input_activate(engine, index, centre_of(&engine->frame, &shown));
    }
}

static void with_focus(JuiEngine *engine, const Place *place, const RecordsA11yAction *record) {
    switch (record->action) {
    case records_a11y_activate: input_key(engine, sdk_key_enter); return;
    case records_a11y_long_press: input_context(engine); return;
    case records_a11y_increment: step(engine, place, sdk_key_right, count_of(record)); return;
    case records_a11y_decrement: step(engine, place, sdk_key_left, count_of(record)); return;
    default: break;
    }
    if (record->action == records_a11y_set_value && record->argument == 0) {
        clear_value(engine);
    }
}

static bool adjusts(uint32_t action) {
    return action == records_a11y_increment || action == records_a11y_decrement;
}

static bool on_target(JuiEngine *engine, const Place *place, const RecordsA11yAction *record) {
    uint32_t index = target_around(&engine->frame, place);
    if (index == jui_row_none || (adjusts(record->action) && place->role != sdk_role_slider)) {
        return false;
    }
    bool activate = record->action == records_a11y_activate;
    if (activate && one_part(role_on(&engine->frame, place, engine->frame.targets[index].node))) {
        press_shown(engine, place, record->node);
        return true;
    }
    uint32_t held = parts_focused_target(engine);
    bool inside = held != jui_row_none && engine->frame.targets[held].node == engine->frame.targets[index].node;
    input_focus_shown(engine, index);
    if (!activate || inside) {
        with_focus(engine, place, record);
    }
    return true;
}

bool jui_engine_a11y_reaches(const JuiEngine *engine, uint32_t identity) {
    Place place;
    return place_of(&engine->frame, identity, &place) && parts_reachable(&engine->frame, place.node) &&
           target_around(&engine->frame, &place) != jui_row_none;
}

JuiApplyStatus access_action(JuiEngine *engine, const RecordsA11yAction *record) {
    Place place;
    engine->text_refused = record->action == records_a11y_set_value;
    if (!place_of(&engine->frame, record->node, &place) || !parts_reachable(&engine->frame, place.node)) {
        return jui_apply_ok;
    }
    engine->focus.keyboard = jui_focus_shown;
    if (record->action == records_a11y_dismiss) {
        (void)parts_bubble(engine, place.node, sdk_event_key, sdk_key_escape);
    } else if (record->action == records_a11y_scroll_forward || record->action == records_a11y_scroll_backward) {
        scroll_pages(engine, place.node, count_of(record), record->action == records_a11y_scroll_backward);
    } else if (on_target(engine, &place, record)) {
        engine->text_refused = false;
    }
    return jui_apply_ok;
}
