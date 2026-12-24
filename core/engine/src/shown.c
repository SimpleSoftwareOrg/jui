#include "shown.h"

#include <string.h>

#include "core/frame/panels.h"
#include "core/frame/scroll.h"

enum {
    spacing_us = 40000,
    halves = 2
};

static uint32_t start_of(const JuiShown *shown, uint32_t picture) {
    uint32_t start = 0;
    for (uint32_t i = 0; i < picture; i++) {
        start += shown->pictures[i].count;
    }
    return start;
}

static void drop_oldest(JuiShown *shown) {
    uint32_t first = shown->pictures[0].count;
    memmove(shown->targets, &shown->targets[first], (start_of(shown, shown->count) - first) * sizeof shown->targets[0]);
    shown->count--;
    memmove(shown->pictures, &shown->pictures[1], shown->count * sizeof shown->pictures[0]);
}

static void add(JuiShown *shown, JuiShownTarget entry) {
    JuiShownPicture *picture = &shown->pictures[shown->count];
    uint32_t place = start_of(shown, shown->count) + picture->count;
    picture->cropped = place == jui_shown_cap;
    if (!picture->cropped) {
        shown->targets[place] = entry;
        picture->count++;
    }
}

static void add_box(JuiEngine *engine, uint32_t node, uint32_t part, JuiRect rect) {
    const JuiFrame *frame = &engine->frame;
    if (jui_frame_shown_rect(frame, node, &rect)) {
        add(&engine->shown, (JuiShownTarget){frame->row[node], frame->item[node], part, rect, jui_frame_origin(frame, node)});
    }
}

static void add_rows(JuiEngine *engine, const JuiTarget *target) {
    const JuiA11yRows *rows = &engine->frame.a11y_rows;
    for (uint32_t i = 0; i < rows->count; i++) {
        const JuiA11yRow *line = &rows->rows[i];
        if (line->node == target->node && line->column == 0) {
            uint32_t left = sdk_left(line->point) + sdk_width(line->size) / halves - sdk_left(target->rect.point);
            uint32_t top = sdk_top(line->point) + sdk_height(line->size) / halves - sdk_top(target->rect.point);
            uint32_t part = parts_event(engine, target->node, sdk_event_part, sdk_point(left, top));
            if (part != 0) {
                add_box(engine, target->node, part, (JuiRect){line->point, line->size});
            }
        }
    }
}

static void add_panels(JuiEngine *engine, uint32_t first_target) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        JuiRect rect;
        if (frame->overlays[i].first_target == first_target && jui_frame_overlay_rect(frame, i, &rect)) {
            add(&engine->shown, (JuiShownTarget){.row = jui_row_none, .rect = rect});
        }
    }
}

static void keep(JuiEngine *engine) {
    JuiShown *shown = &engine->shown;
    const JuiFrame *frame = &engine->frame;
    while (shown->count > 0 && (shown->count == jui_shown_pictures || start_of(shown, shown->count) + frame->target_count > jui_shown_cap)) {
        drop_oldest(shown);
    }
    shown->pictures[shown->count] = (JuiShownPicture){0, 0, false, false};
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    add_panels(engine, frame->target_count);
    for (uint32_t i = frame->target_count; i > floor; i--) {
        const JuiTarget *target = &frame->targets[i - 1];
        add_rows(engine, target);
        add_box(engine, target->node, 0, target->rect);
        add_panels(engine, i - 1);
    }
    shown->count++;
}

static bool by_person(const RecordsHeader *header) {
    const RecordsPointer *pointer = (const void *)header;
    bool lands = header->kind == records_kind_pointer && pointer->phase == records_pointer_down;
    return (settle_user_input(header->kind) && !lands) || header->kind == records_kind_viewport || header->kind == records_kind_preferences;
}

static bool by_agent(const RecordsHeader *header) {
    return !settle_user_input(header->kind) && header->kind != records_kind_frame;
}

void shown_record(JuiEngine *engine, const RecordsHeader *header) {
    JuiShown *shown = &engine->shown;
    shown->acted = shown->acted || by_person(header) || jui_engine_gliding(engine);
    const JuiShownPicture *last = shown->count > 0 ? &shown->pictures[shown->count - 1] : 0;
    bool due = last == 0 || (last->replaced && engine->clock >= last->end + spacing_us);
    if (due && !shown->acted && engine->frame.nodes != 0 && by_agent(header)) {
        keep(engine);
    }
}

void shown_gone(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_shown_cap; i++) {
        engine->shown.targets[i].row = jui_row_none;
    }
}

void shown_handed(JuiEngine *engine) {
    JuiShown *shown = &engine->shown;
    if (shown->acted) {
        shown->count = 0;
        shown->acted = false;
    }
    JuiShownPicture *last = shown->count > 0 ? &shown->pictures[shown->count - 1] : 0;
    if (last != 0 && !last->replaced) {
        last->end = engine->clock;
        last->replaced = true;
    }
}

static uint32_t picture_at(const JuiShown *shown, uint64_t time) {
    uint32_t picture = shown->acted ? shown->count : 0;
    while (picture < shown->count && shown->pictures[picture].replaced && shown->pictures[picture].end + jui_shown_us <= time) {
        picture++;
    }
    return picture;
}

ShownFound shown_find(const JuiEngine *engine, SdkPoint point, uint64_t time, JuiShownTarget *found) {
    const JuiShown *shown = &engine->shown;
    uint32_t picture = picture_at(shown, time);
    if (picture == shown->count) {
        return shown_unknown;
    }
    const JuiShownTarget *first = &shown->targets[start_of(shown, picture)];
    for (uint32_t i = 0; i < shown->pictures[picture].count; i++) {
        if (parts_inside(first[i].rect, point)) {
            *found = first[i];
            return first[i].row != jui_row_none ? shown_target : shown_nothing;
        }
    }
    return shown->pictures[picture].cropped ? shown_unknown : shown_nothing;
}
