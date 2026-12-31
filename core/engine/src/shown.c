#include "shown.h"

#include <string.h>

#include "core/frame/acts.h"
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
    shown->used -= first;
    memmove(shown->targets, &shown->targets[first], shown->used * sizeof shown->targets[0]);
    shown->count--;
    memmove(shown->pictures, &shown->pictures[1], shown->count * sizeof shown->pictures[0]);
}

__attribute__((noinline)) static void add(JuiShown *shown, const JuiShownTarget *entry) {
    JuiShownPicture *picture = &shown->pictures[shown->count];
    picture->cropped = shown->used == jui_shown_cap;
    if (!picture->cropped) {
        shown->targets[shown->used] = *entry;
        shown->used++;
        picture->count++;
    }
}

static void add_rows(JuiEngine *engine, const JuiTarget *target, JuiShownTarget *box) {
    const JuiA11yRows *rows = &engine->frame.a11y_rows;
    for (uint32_t i = 0; i < rows->count; i++) {
        const JuiA11yRow *line = &rows->rows[i];
        if (line->node == target->node && line->column == 0) {
            uint32_t left = sdk_left(line->point) + sdk_width(line->size) / halves - sdk_left(target->rect.point);
            uint32_t top = sdk_top(line->point) + sdk_height(line->size) / halves - sdk_top(target->rect.point);
            box->part = parts_event(engine, target->node, sdk_event_part, sdk_point(left, top));
            box->rect = (JuiRect){line->point, line->size};
            if (box->part != 0 && jui_frame_shown_rect(&engine->frame, target->node, &box->rect)) {
                add(&engine->shown, box);
            }
        }
    }
}

static void add_target(JuiEngine *engine, const JuiTarget *target) {
    JuiShownTarget box = {target->row & UINT16_MAX, 0, target->item, 0, target->rect, jui_frame_origin(&engine->frame, target->node)};
    if (jui_frame_shown_rect(&engine->frame, target->node, &box.rect)) {
        JuiRect rect = box.rect;
        uint32_t word = parts_word(engine, target->node, false);
        box.act = jui_act_hash(engine, target->node);
        if (word == 0) {
            add_rows(engine, target, &box);
        }
        box.part = word;
        box.rect = rect;
        add(&engine->shown, &box);
    }
}

static void add_panels(JuiEngine *engine, uint32_t first_target) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        JuiRect rect;
        if (frame->overlays[i].first_target == first_target && jui_frame_overlay_rect(frame, i, &rect)) {
            add(&engine->shown, &(JuiShownTarget){.row = jui_shown_ground, .rect = rect});
        }
    }
}

static void keep(JuiEngine *engine) {
    JuiShown *shown = &engine->shown;
    const JuiFrame *frame = &engine->frame;
    while (shown->count > 0 && (shown->count == jui_shown_pictures || shown->used + frame->target_count > jui_shown_cap)) {
        drop_oldest(shown);
    }
    shown->pictures[shown->count] = (JuiShownPicture){0, 0, false, false};
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    add_panels(engine, frame->target_count);
    for (uint32_t i = frame->target_count; i > floor; i--) {
        add_target(engine, &frame->targets[i - 1]);
        add_panels(engine, i - 1);
    }
    shown->count++;
}

static bool by_person(const RecordsHeader *header) {
    const RecordsPointer *pointer = (const void *)header;
    bool hovers = header->kind == records_kind_pointer && pointer->phase == records_pointer_move && pointer->buttons == 0;
    bool lands = header->kind == records_kind_pointer && pointer->phase == records_pointer_down;
    return (settle_user_input(header->kind) && !lands && !hovers) || header->kind == records_kind_viewport || header->kind == records_kind_preferences;
}

static bool moves_on(const RecordsHeader *header) {
    const RecordsPointer *pointer = (const void *)header;
    return header->kind == records_kind_pointer ? pointer->phase == records_pointer_scroll : by_person(header);
}

static bool by_agent(const RecordsHeader *header) {
    return !settle_user_input(header->kind) && header->kind != records_kind_frame;
}

void shown_record(JuiEngine *engine, const RecordsHeader *header) {
    const JuiShown *shown = &engine->shown;
    const JuiShownPicture *last = shown->count > 0 ? &shown->pictures[shown->count - 1] : 0;
    bool due = last == 0 || (last->replaced && engine->clock >= last->end + spacing_us);
    if (due && !shown->acted && engine->frame.nodes != 0 && by_agent(header)) {
        keep(engine);
    }
}

void shown_applied(JuiEngine *engine, const RecordsHeader *header) {
    jui_frame_record_applied(engine, header->kind);
    if (moves_on(header)) {
        engine->acted.active = false;
    }
    engine->shown.acted = engine->shown.acted || by_person(header) || jui_engine_gliding(engine);
}

void shown_gone(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_shown_cap; i++) {
        engine->shown.targets[i].row = jui_shown_ground;
        engine->shown.targets[i].item = shown_deleted;
    }
}

static uint32_t row_after(const JuiTables *tables, uint32_t row, uint32_t surface) {
    if (row >= jui_row_cap || jui_component_event(tables, row) == 0) {
        return jui_row_none;
    }
    uint32_t next = jui_component_named(tables, surface, tables->id_hash[row]);
    bool same = next != jui_row_none && jui_component_kind(tables, next) == jui_component_kind(tables, row) &&
        jui_component_catalog(tables, next) == jui_component_catalog(tables, row);
    return same ? next : jui_row_none;
}

static bool acted_just_now(const JuiEngine *engine, JuiPlace place) {
    const JuiPress *last = &engine->acted;
    return last->active && place.row == last->place.row && place.item == last->place.item && engine->clock < last->down + jui_meant_again_us;
}

static uint32_t row_now(const JuiEngine *engine, uint32_t row, uint32_t gone) {
    const JuiTables *tables = &engine->tables;
    uint32_t surface = row < jui_row_cap ? jui_component_surface(tables, row) : engine->surface;
    if (surface == engine->surface || surface == jui_row_none) {
        return row;
    }
    uint32_t next = row_after(tables, row, engine->surface);
    return next != jui_row_none || surface == gone ? next : row;
}

static uint32_t row_carried(const JuiEngine *engine, JuiPlace place, uint32_t gone) {
    uint32_t next = row_now(engine, place.row, gone);
    return next != place.row && acted_just_now(engine, place) ? jui_row_none : next;
}

__attribute__((noinline, minsize)) static void press_follows(JuiEngine *engine, uint32_t gone) {
    JuiPlace *places[] = {&engine->acted.place, &engine->meant.place, &engine->meant.told, &engine->effect.place};
    bool stood = engine->press.place.row != jui_row_none;
    engine->press.place.row = row_carried(engine, engine->press.place, gone);
    engine->press.armed = engine->press.armed && (!stood || engine->press.place.row != jui_row_none);
    for (uint32_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        places[i]->row = row_now(engine, places[i]->row, gone);
    }
}

static void pictures_follow(JuiEngine *engine, uint32_t gone) {
    JuiShown *shown = &engine->shown;
    for (uint32_t i = 0; i < shown->used; i++) {
        JuiShownTarget *target = &shown->targets[i];
        bool ground = target->row == jui_shown_ground;
        uint32_t next = ground ? jui_shown_ground : row_carried(engine, (JuiPlace){target->row, target->item}, gone);
        target->item = next != jui_row_none ? target->item : shown_deleted;
        target->row = next & jui_shown_ground;
    }
}

void shown_replaced(JuiEngine *engine, uint32_t gone) {
    if (engine->surface == gone) {
        return;
    }
    pictures_follow(engine, gone);
    press_follows(engine, gone);
}

void shown_handed(JuiEngine *engine) {
    JuiShown *shown = &engine->shown;
    if (shown->acted) {
        shown->count = 0;
        shown->used = 0;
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

static void expect_shown(JuiEngine *engine, uint32_t row, uint32_t item, uint64_t time) {
    const JuiShown *shown = &engine->shown;
    JuiMeant *meant = &engine->meant;
    for (uint32_t i = start_of(shown, picture_at(shown, time)); i < shown->used; i++) {
        if (shown->targets[i].row == row && shown->targets[i].item == item) {
            meant->act = shown->targets[i].act;
            meant->parts = shown->targets[i].part;
            return;
        }
    }
    uint32_t index = parts_target_of(&engine->frame, row, item);
    meant->act = index != jui_row_none ? jui_act_hash(engine, engine->frame.targets[index].node) : 0;
    meant->parts = index != jui_row_none ? parts_word(engine, engine->frame.targets[index].node, false) : 0;
}

__attribute__((minsize)) void shown_expect(JuiEngine *engine, uint32_t row, uint32_t item, uint64_t time) {
    JuiMeant *meant = &engine->meant;
    uint64_t since = time - meant->told_at;
    bool told = meant->told.row == row && meant->told.item == item;
    bool again = told && (engine->key_repeated || since < jui_meant_again_us);
    expect_shown(engine, row, item, time);
    meant->act = again ? jui_act_never : meant->act;
    meant->parts = again ? jui_act_never : meant->parts;
    meant->place = (JuiPlace){told && !again && since < jui_meant_told_us ? jui_row_none : row, item};
    meant->time = time;
}

__attribute__((minsize)) void shown_find(const JuiEngine *engine, SdkPoint point, uint64_t time, JuiShownTarget *found) {
    const JuiShown *shown = &engine->shown;
    uint32_t picture = picture_at(shown, time);
    if (picture == shown->count) {
        return;
    }
    const JuiShownTarget *first = &shown->targets[start_of(shown, picture)];
    for (uint32_t i = 0; i < shown->pictures[picture].count; i++) {
        if (parts_inside(first[i].rect, point)) {
            *found = first[i];
            return;
        }
    }
    if (!shown->pictures[picture].cropped) {
        *found = (JuiShownTarget){.row = jui_shown_ground};
    }
}
