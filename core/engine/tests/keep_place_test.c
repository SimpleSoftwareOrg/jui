#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "keep_rows.h"
#include "kit.h"

enum {
    many_rows = 60,
    few_rows = 9,
    walks = 60,
    walk_of_four_layouts = 151,
    walk_steps = 25,
    rest_frames = 3,
    most_layouts = 4,
    middle = 150,
    glide_frames = 40,
    frame_time = 16000,
    start_time = 1000000
};

static const Opening openings[] = {
    {shape_list, 60, 410, 0}, {shape_list, 60, 1210, 0}, {shape_column, 40, 410, 0},
    {shape_page, few_rows, 215, 0}, {shape_last, few_rows, 215, 0},
    {shape_page, 60, 60, 410}, {shape_last, 60, 120, 410}, {shape_last, 60, 120, 0},
};

static bool at_limit(int64_t way) {
    bool limited = true;
    for (uint32_t i = 0; i < engine.frame.scroll_count; i++) {
        const JuiScroll *scroll = &engine.frame.scrolls[i];
        limited = limited && scroll->offset == (way < 0 ? 0 : jui_scroll_limit(scroll));
    }
    return limited;
}

static bool stays(const Picture *before, const Picture *after) {
    const Part *held = held_of(before);
    const Part *now = held != 0 ? part_of(after, held->name) : 0;
    return held == 0 || (now != 0 && (now->top == held->top || at_limit(now->top - held->top)));
}

static bool rests(const Opening *opening, const Picture *after) {
    static Picture later;
    bool still = true;
    for (uint32_t frame = 0; frame < rest_frames; frame++) {
        engine.data_unsettled = true;
        jui_engine_frame(&engine);
        look(opening, &later);
        for (uint32_t i = 0; i < after->count; i++) {
            const Part *part = part_of(&later, after->parts[i].name);
            still = still && (!after->parts[i].whole || (part != 0 && part->top == after->parts[i].top));
        }
    }
    return still;
}

static void changes(ctest_t *test, const Opening *opening, Change change) {
    static Picture before;
    static Picture after;
    look(opening, &before);
    uint32_t builds = engine.builds;
    change_rows(&before, change);
    jui_engine_frame(&engine);
    CHECK(test, engine.builds - builds <= most_layouts);
    look(opening, &after);
    CHECK(test, stays(&before, &after));
    CHECK(test, rests(opening, &after));
}

static void what_is_seen_stays(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof openings / sizeof *openings; i++) {
        for (uint32_t change = 0; change < change_total; change++) {
            open_page(&openings[i]);
            changes(test, &openings[i], change);
        }
    }
}

static int64_t top_of(const Opening *opening, uint32_t name) {
    static Picture picture;
    look(opening, &picture);
    const Part *part = part_of(&picture, name);
    return part != 0 ? part->top : nowhere;
}

static void near_the_end_it_stays_too(ctest_t *test) {
    Opening list = {shape_list, many_rows, 9000, 0};
    open_page(&list);
    uint32_t end = engine.frame.scrolls[0].offset;
    for (uint32_t back = 0; back < screen_height; back += 4) {
        list.page = end - back;
        for (uint32_t change = change_drop_cut; change < change_drop_seen; change++) {
            open_page(&list);
            changes(test, &list, change);
        }
    }
}

static uint32_t walk_state;

static uint32_t next_below(uint32_t limit) {
    walk_state = walk_state * 1103515245u + 12345u;
    return (walk_state >> 16) % limit;
}

static Change next_change(uint32_t most) {
    Change change = next_below(change_total);
    if (model.count < 6) {
        return change_front;
    }
    return model.count > most ? change_drop_cut : change;
}

static uint32_t page_offset(void) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot_root));
    return scroll != 0 ? scroll->offset : 0;
}

static void it_stays_all_along_a_walk(ctest_t *test) {
    static const Opening shapes[] = {
        {shape_column, 30, 60, 0}, {shape_page, few_rows, 60, 0}, {shape_last, few_rows, 60, 0}, {shape_page, 60, 60, 0}, {shape_last, 60, 60, 0}
    };
    for (uint32_t i = 0; i <= walks; i++) {
        walk_state = i < walks ? i : walk_of_four_layouts;
        const Opening *opening = &shapes[walk_state % 5];
        open_page(opening);
        for (uint32_t step = 0; step < walk_steps; step++) {
            kit_scroll(&engine, middle, next_below(2) * (screen_height - 10) + 5, (int32_t)next_below(500) - 170);
            jui_engine_frame(&engine);
            if (page_offset() > 0) {
                changes(test, opening, next_change(opening->shape == shape_column ? 32 : 80));
            }
        }
    }
}

static void at_the_very_start_the_new_row_is_on_top(ctest_t *test) {
    static const Opening tops[] = {{shape_list, 60, 0, 0}, {shape_column, 40, 0, 0}};
    for (uint32_t i = 0; i < sizeof tops / sizeof *tops; i++) {
        open_page(&tops[i]);
        insert_row(0, 2);
        put_model();
        jui_engine_frame(&engine);
        CHECK_EQ_I64(test, top_of(&tops[i], new_name * name_step), 0);
    }
}

static void at_the_very_end_a_row_below_stays_below(ctest_t *test) {
    static const Opening ends[] = {{shape_list, 60, 9000, 0}, {shape_column, 40, 9000, 0}, {shape_last, 60, 9000, 9000}};
    static Picture before;
    static Picture after;
    for (uint32_t i = 0; i < sizeof ends / sizeof *ends; i++) {
        open_page(&ends[i]);
        look(&ends[i], &before);
        const Part *last = part_of(&before, model.names[model.count - 1] * name_step);
        CHECK(test, last != 0 && last->end <= screen_height);
        insert_row(model.count, 2);
        put_model();
        jui_engine_frame(&engine);
        look(&ends[i], &after);
        CHECK(test, last != 0 && part_of(&after, last->name) != 0 && part_of(&after, last->name)->top == last->top);
        CHECK(test, part_of(&after, new_name * name_step) == 0);
        changes(test, &ends[i], change_front);
    }
}

static void flick(const Opening *opening) {
    open_page(opening);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){middle, 300, start_time});
    jui_engine_frame(&engine);
    for (uint32_t i = 1; i <= 5; i++) {
        kit_touch_at(&engine, records_pointer_move, (KitPlace){middle, 300 - 20 * i, start_time + i * frame_time});
        jui_engine_frame(&engine);
    }
    kit_touch_at(&engine, records_pointer_up, (KitPlace){middle, 200, start_time + 5 * frame_time});
    jui_engine_frame(&engine);
}

static void glide(const Opening *opening, uint32_t comes, int64_t *places, uint32_t watched) {
    flick(opening);
    for (uint32_t frame = 0; frame < glide_frames; frame++) {
        kit_tick(&engine, start_time + (6 + frame) * frame_time);
        if (frame >= comes && frame % 3 == 0) {
            insert_row(0, 1 + frame % 4);
            put_model();
        }
        jui_engine_frame(&engine);
        places[frame] = top_of(opening, watched);
    }
}

static void a_glide_goes_on_as_if_nothing_came(ctest_t *test) {
    static const Opening pages[] = {{shape_list, 60, 410, 0}, {shape_column, 25, 210, 0}};
    static int64_t alone[glide_frames];
    static int64_t disturbed[glide_frames];
    for (uint32_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        uint32_t seen = 0;
        glide(&pages[i], glide_frames, alone, 112 * name_step);
        CHECK(test, alone[0] > alone[5]);
        glide(&pages[i], 2, disturbed, 112 * name_step);
        for (uint32_t frame = 0; frame < glide_frames; frame++) {
            CHECK_EQ_I64(test, disturbed[frame], alone[frame]);
            seen += alone[frame] != nowhere;
        }
        CHECK(test, seen > 5);
    }
}

static void a_field_with_the_caret_stays(ctest_t *test) {
    static const Opening page = {shape_page, few_rows, 230, 0};
    static const uint32_t above[] = {1, 2, 3, 1};
    const uint32_t field = slot_foot + 1;
    open_page(&page);
    kit_component(&engine, slot_foot, "above", "Column");
    kit_template(&engine, slot_foot, slot_line, "/above");
    kit_data_length(&engine, "/above", 1);
    kit_component(&engine, field, "field", "TextField");
    kit_text(&engine, field, "label", "Name");
    kit_bound(&engine, field, "value", "/name");
    kit_data_text(&engine, "/name", "Ada");
    jui_engine_frame(&engine);
    int64_t place = top_of(&page, field);
    CHECK(test, place > 0 && place + 40 < screen_height);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){middle, (uint32_t)place + 40, start_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){middle, (uint32_t)place + 40, start_time + frame_time});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, field)]);
    for (uint32_t i = 0; i < sizeof above / sizeof *above; i++) {
        kit_data_length(&engine, "/above", above[i]);
        jui_engine_frame(&engine);
        CHECK_EQ_I64(test, top_of(&page, field), place);
    }
}

static void bar(uint32_t phase, uint32_t top, uint32_t step) {
    kit_pointer_at(&engine, phase, (KitPlace){screen_width - 5, top, start_time + step * frame_time});
    jui_engine_frame(&engine);
}

static void a_bar_that_is_dragged_stays_in_the_hand(ctest_t *test) {
    static Picture before;
    static Picture after;
    JuiThumb thumb = {0, 0, 0, 0, 0};
    open_page(&openings[0]);
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_tick(&engine, start_time);
    jui_engine_frame(&engine);
    CHECK(test, jui_scroll_thumb(&engine, &engine.frame.scrolls[0], &thumb));
    bar(records_pointer_down, thumb.start + 2, 1);
    bar(records_pointer_move, thumb.start + 40, 2);
    CHECK(test, engine.drag.thumb);
    look(&openings[0], &before);
    insert_row(0, 2);
    put_model();
    jui_engine_frame(&engine);
    look(&openings[0], &after);
    CHECK(test, engine.drag.thumb && stays(&before, &after));
    uint32_t offset = engine.frame.scrolls[0].offset;
    bar(records_pointer_move, thumb.start + 80, 3);
    CHECK(test, engine.drag.thumb && engine.frame.scrolls[0].offset > offset);
}

static void a_page_made_anew_begins_at_its_start(ctest_t *test) {
    static const Opening again = {shape_column, 40, 410, 0};
    for (uint32_t frames = 0; frames < 2; frames++) {
        open_page(&again);
        kit_delete(&engine);
        if (frames > 0) {
            jui_engine_frame(&engine);
        }
        kit_create(&engine);
        put_rows(&again);
        insert_row(0, 2);
        put_model();
        jui_engine_frame(&engine);
        CHECK_EQ_I64(test, top_of(&again, new_name * name_step), 0);
    }
}

static void nothing_is_kept_at_rest(ctest_t *test) {
    open_page(&openings[0]);
    uint32_t builds = engine.builds;
    jui_engine_frame(&engine);
    uint32_t still = engine.builds - builds;
    CHECK_EQ_U64(test, engine.holds.count, 0);
    builds = engine.builds;
    insert_row(0, 2);
    put_model();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.builds - builds, still);
}

CTEST_SUITE("keep_place",
            {"what_is_seen_stays", what_is_seen_stays},
            {"near_the_end_it_stays_too", near_the_end_it_stays_too},
            {"it_stays_all_along_a_walk", it_stays_all_along_a_walk},
            {"at_the_very_start_the_new_row_is_on_top", at_the_very_start_the_new_row_is_on_top},
            {"at_the_very_end_a_row_below_stays_below", at_the_very_end_a_row_below_stays_below},
            {"a_glide_goes_on_as_if_nothing_came", a_glide_goes_on_as_if_nothing_came},
            {"a_field_with_the_caret_stays", a_field_with_the_caret_stays},
            {"a_bar_that_is_dragged_stays_in_the_hand", a_bar_that_is_dragged_stays_in_the_hand},
            {"a_page_made_anew_begins_at_its_start", a_page_made_anew_begins_at_its_start},
            {"nothing_is_kept_at_rest", nothing_is_kept_at_rest})
