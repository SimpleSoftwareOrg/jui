#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_part,
    slot_other,
    slot_near,
    slot_far,
    item_total = 60,
    few_items = 5,
    more_items = 10,
    first_id = 100,
    uneven_step = 7,
    uneven_parts = 9,
    row_lines = 3,
    screen_width = 300,
    screen_height = 200,
    wheel = 70,
    far_away = 1000000,
    path_bytes = 48,
    start_time = 1000000,
    move_time = 8000,
    rest_time = 5000000,
    glide_frames = 1000,
    layouts_most = 2,
    key_home = records_key_named_base + records_named_home
};

typedef struct {
    uint32_t list;
    uint32_t total;
    bool across;
} Walked;

static JuiEngine engine;
static bool seen[item_total + more_items];
static int32_t tops[item_total + more_items];

static void start(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_part, "part", "Text");
    kit_text(&engine, slot_part, "text", "Part");
}

static void put_list(uint32_t slot, const char *identifier, const char *items) {
    kit_component(&engine, slot, identifier, "List");
    kit_template(&engine, slot, slot_item, items);
}

static void put_item(const char *type) {
    kit_component(&engine, slot_item, "item", type);
    kit_template(&engine, slot_item, slot_part, "parts");
}

static void put_row(const char *items, uint32_t index, uint32_t identity) {
    char path[path_bytes];
    snprintf(path, sizeof path, "%s/%u/id", items, index);
    kit_data_number(&engine, path, identity);
    snprintf(path, sizeof path, "%s/%u/parts", items, index);
    kit_data_length(&engine, path, 1 + identity * uneven_step % uneven_parts);
}

static void put_rows(const char *items, uint32_t from, uint32_t count) {
    kit_data_delete(&engine, items);
    kit_data_length(&engine, items, count);
    for (uint32_t i = 0; i < count; i++) {
        put_row(items, i, from + i);
    }
}

static void put_low_rows(const char *items) {
    for (uint32_t i = 0; i < few_items; i++) {
        put_row(items, i, i * uneven_parts);
    }
}

static void one_list(uint32_t count) {
    start();
    put_list(slot_root, "root", "/rows");
    put_item("Column");
    put_rows("/rows", first_id, count);
    jui_engine_frame(&engine);
}

static const JuiScroll *scroll_of(uint32_t slot) {
    return jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot));
}

static uint32_t along(uint32_t pair, bool across) {
    return across ? sdk_left(pair) : sdk_top(pair);
}

static int32_t top_of(const Walked *walked, uint32_t node) {
    const JuiScroll *scroll = scroll_of(walked->list);
    uint32_t start_of_view = along(scroll->rect.point, walked->across) + scroll->remainder;
    return (int32_t)along(engine.frame.point[node], walked->across) - (int32_t)start_of_view;
}

static bool in_view(const Walked *walked, uint32_t node) {
    int32_t top = top_of(walked, node);
    int32_t size = (int32_t)along(engine.frame.size[node], walked->across);
    int32_t view = (int32_t)along(scroll_of(walked->list)->rect.size, walked->across);
    return top < view && top + size > 0;
}

static void look(const Walked *walked) {
    uint32_t list = kit_node_of(&engine, walked->list);
    for (uint32_t i = 0; i < walked->total; i++) {
        tops[i] = INT32_MAX;
    }
    for (uint32_t i = 0; i < engine.frame.count[list]; i++) {
        uint32_t node = engine.frame.first[list] + i;
        if (!jui_frame_hidden(&engine.frame, node) && in_view(walked, node)) {
            tops[engine.frame.index[node]] = top_of(walked, node);
            seen[engine.frame.index[node]] = true;
        }
    }
}

static uint32_t unseen(uint32_t total) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < total; i++) {
        count += seen[i] ? 0 : 1;
    }
    return count;
}

static void turn(const Walked *walked, int32_t delta) {
    const JuiScroll *scroll = scroll_of(walked->list);
    uint32_t left = sdk_left(scroll->rect.point) + 1;
    uint32_t top = sdk_top(scroll->rect.point) + 1;
    if (walked->across) {
        kit_scroll_sideways(&engine, left, top, delta);
    } else {
        kit_scroll(&engine, left, top, delta);
    }
    jui_engine_frame(&engine);
}

static int32_t moved_from(ctest_t *test, const int32_t *before, uint32_t total) {
    int32_t moved = 0;
    for (uint32_t item = 0; item < total; item++) {
        bool stayed = before[item] != INT32_MAX && tops[item] != INT32_MAX;
        int32_t step = stayed ? before[item] - tops[item] : 0;
        CHECK(test, step == 0 || moved == 0 || step == moved);
        moved = step != 0 ? step : moved;
    }
    return moved;
}

static void steps(ctest_t *test, const Walked *walked, int32_t delta) {
    look(walked);
    for (uint32_t i = 0; i < item_total * uneven_parts; i++) {
        int32_t before[item_total + more_items];
        memcpy(before, tops, sizeof before);
        turn(walked, delta);
        look(walked);
        int32_t moved = moved_from(test, before, walked->total);
        CHECK(test, moved == 0 || (moved > 0) == (delta > 0));
        CHECK(test, moved <= wheel && moved >= -wheel);
    }
}

static void walk(ctest_t *test, const Walked *walked, int32_t delta) {
    memset(seen, 0, sizeof seen);
    steps(test, walked, delta);
    CHECK_EQ_U64(test, unseen(walked->total), 0);
}

static void both_ways(ctest_t *test, const Walked *walked) {
    walk(test, walked, wheel);
    CHECK_EQ_U64(test, scroll_of(walked->list)->offset, jui_scroll_limit(scroll_of(walked->list)));
    walk(test, walked, -wheel);
    CHECK_EQ_U64(test, scroll_of(walked->list)->offset, 0);
    CHECK_EQ_I64(test, tops[0], 0);
    turn(walked, far_away);
    look(walked);
    CHECK(test, tops[walked->total - 1] != INT32_MAX);
    walk(test, walked, -wheel);
    CHECK_EQ_I64(test, tops[0], 0);
}

static void every_uneven_item_comes_by(ctest_t *test) {
    one_list(item_total);
    both_ways(test, &(Walked){slot_root, item_total, false});
}

static void a_list_across_keeps_the_same_rules(ctest_t *test) {
    start();
    put_list(slot_root, "root", "/rows");
    kit_text(&engine, slot_root, "direction", "horizontal");
    put_item("Row");
    put_rows("/rows", first_id, item_total);
    jui_engine_frame(&engine);
    both_ways(test, &(Walked){slot_root, item_total, true});
}

static void rows_of_buttons(void) {
    static const uint32_t buttons[] = {slot_part, slot_near, slot_far};
    static const char *const words[] = {"Part", "Part of a row", "Part of a row that is long"};
    char path[path_bytes];
    start();
    put_list(slot_root, "root", "/rows");
    kit_component(&engine, slot_item, "item", "Row");
    kit_children(&engine, slot_item, buttons, row_lines);
    for (uint32_t i = 0; i < row_lines; i++) {
        snprintf(path, sizeof path, "button%u", i);
        kit_component(&engine, buttons[i], path, "Button");
        kit_child_at(&engine, buttons[i], "child", slot_other);
    }
    kit_component(&engine, slot_other, "other", "Text");
    kit_bound(&engine, slot_other, "text", "name");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, first_id + i);
        snprintf(path, sizeof path, "/rows/%u/name", i);
        kit_data_text(&engine, path, words[i * uneven_step / few_items % row_lines]);
    }
    jui_engine_frame(&engine);
}

static uint32_t most_lines(void) {
    uint32_t most = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        uint32_t line = sdk_height(engine.frame.flow[node]);
        most = line >= most ? line + 1 : most;
    }
    return most;
}

static void rows_of_one_to_three_lines_come_by(ctest_t *test) {
    rows_of_buttons();
    CHECK_EQ_U64(test, most_lines(), row_lines);
    both_ways(test, &(Walked){slot_root, item_total, false});
}

static void they_come_by_with_the_focus_out_of_view(ctest_t *test) {
    rows_of_buttons();
    kit_click(&engine, 1, 1);
    jui_engine_frame(&engine);
    uint32_t focused = engine.focus.item;
    CHECK(test, focused != jui_row_none);
    both_ways(test, &(Walked){slot_root, item_total, false});
    CHECK_EQ_U64(test, engine.focus.item, focused);
    turn(&(Walked){slot_root, item_total, false}, far_away);
    kit_click(&engine, 1, screen_height - 1);
    jui_engine_frame(&engine);
    CHECK(test, engine.focus.item != focused);
    turn(&(Walked){slot_root, item_total, false}, -far_away);
    both_ways(test, &(Walked){slot_root, item_total, false});
}

static void two_lists_of_one_template_have_their_own_heights(ctest_t *test) {
    static const uint32_t lists[] = {slot_near, slot_far};
    start();
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, lists, 2);
    put_list(slot_near, "near", "/near");
    put_list(slot_far, "far", "/far");
    kit_number(&engine, slot_near, "weight", 1);
    kit_number(&engine, slot_far, "weight", 1);
    put_item("Column");
    put_rows("/near", first_id, item_total);
    put_low_rows("/far");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_scroll_limit(scroll_of(slot_far)), 0);
    both_ways(test, &(Walked){slot_near, item_total, false});
    CHECK_EQ_U64(test, jui_scroll_limit(scroll_of(slot_far)), 0);
}

static void items_put_in_front_leave_the_picture(ctest_t *test) {
    const Walked walked = {slot_root, item_total, false};
    const Walked after = {slot_root, item_total + more_items, false};
    int32_t before[item_total];
    one_list(item_total);
    for (uint32_t i = 0; i < more_items; i++) {
        turn(&walked, wheel);
    }
    look(&walked);
    memcpy(before, tops, sizeof before);
    put_rows("/rows", first_id - more_items, item_total + more_items);
    jui_engine_frame(&engine);
    look(&after);
    for (uint32_t i = 0; i < item_total; i++) {
        CHECK_EQ_I64(test, tops[i + more_items], before[i]);
    }
    steps(test, &after, -wheel);
    CHECK_EQ_I64(test, tops[0], 0);
}

static bool view_is_filled(const Walked *walked) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, walked->list);
    uint32_t first = frame->first[list];
    uint32_t last = first + frame->count[list] - 1;
    int32_t end = top_of(walked, last) + (int32_t)sdk_height(frame->size[last]);
    bool whole = frame->index[first] == 0 && frame->index[last] + 1 == walked->total && top_of(walked, first) == 0;
    return top_of(walked, first) <= 0 && (end >= screen_height || whole);
}

static void a_low_first_item_does_not_shift_the_offset(ctest_t *test) {
    const Walked walked = {slot_root, few_items * 2, false};
    start();
    put_list(slot_root, "root", "/rows");
    put_item("Column");
    put_row("/rows", 0, 0);
    for (uint32_t i = 1; i < walked.total; i++) {
        put_row("/rows", i, few_items + i * uneven_parts);
    }
    jui_engine_frame(&engine);
    uint32_t content = scroll_of(slot_root)->content;
    for (uint32_t i = 1; i <= more_items; i++) {
        turn(&walked, wheel);
        CHECK_EQ_U64(test, scroll_of(slot_root)->offset, i * wheel);
        CHECK_EQ_U64(test, scroll_of(slot_root)->content, content);
    }
}

static void a_way_back_right_after_the_end_is_not_lost(ctest_t *test) {
    const Walked walked = {slot_root, item_total, false};
    one_list(item_total);
    kit_scroll(&engine, 1, 1, far_away);
    kit_scroll(&engine, 1, 1, -(int32_t)screen_height);
    jui_engine_frame(&engine);
    CHECK(test, view_is_filled(&walked));
    CHECK(test, scroll_of(slot_root)->offset < jui_scroll_limit(scroll_of(slot_root)));
}

static void a_child_named_many_times_has_many_places(ctest_t *test) {
    static uint32_t children[item_total];
    for (uint32_t i = 0; i < item_total; i++) {
        children[i] = slot_part;
    }
    start();
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, item_total);
    jui_engine_frame(&engine);
    uint32_t content = scroll_of(slot_root)->content;
    for (uint32_t i = 1; i <= more_items; i++) {
        uint32_t builds = engine.builds;
        turn(&(Walked){slot_root, item_total, false}, wheel);
        CHECK_EQ_U64(test, engine.builds, builds + 1);
        CHECK_EQ_U64(test, scroll_of(slot_root)->offset, i * wheel);
        CHECK_EQ_U64(test, scroll_of(slot_root)->content, content);
    }
}

static void fewer_items_fill_the_view(ctest_t *test) {
    static const uint32_t counts[] = {item_total, item_total / 2, few_items, 1};
    for (uint32_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        one_list(item_total);
        turn(&(Walked){slot_root, item_total, false}, far_away);
        put_rows("/rows", first_id, counts[i]);
        jui_engine_frame(&engine);
        CHECK(test, view_is_filled(&(Walked){slot_root, counts[i], false}));
    }
}

static void a_list_emptied_and_filled_again_starts_at_its_top(ctest_t *test) {
    one_list(item_total);
    turn(&(Walked){slot_root, item_total, false}, far_away);
    kit_data_length(&engine, "/rows", 0);
    kit_data_delete(&engine, "/rows");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.count[kit_node_of(&engine, slot_root)], 0);
    CHECK_EQ_U64(test, scroll_of(slot_root)->offset, 0);
    put_rows("/rows", first_id, item_total);
    jui_engine_frame(&engine);
    CHECK(test, view_is_filled(&(Walked){slot_root, item_total, false}));
}

static uint32_t most_layouts_up(int32_t delta) {
    uint32_t most = 0;
    turn(&(Walked){slot_root, item_total, false}, far_away);
    while (scroll_of(slot_root)->offset > 0) {
        uint32_t builds = engine.builds;
        turn(&(Walked){slot_root, item_total, false}, -delta);
        most = engine.builds - builds > most ? engine.builds - builds : most;
    }
    return most;
}

static void a_way_up_lays_out_twice_at_most(ctest_t *test) {
    one_list(item_total);
    for (int32_t delta = wheel; delta < wheel * more_items; delta += wheel) {
        CHECK(test, most_layouts_up(delta) <= layouts_most);
    }
}

static void a_list_at_rest_asks_for_no_frame(ctest_t *test) {
    static const int32_t deltas[] = {0, wheel, far_away, -wheel, -far_away};
    one_list(item_total);
    for (uint32_t i = 0; i < sizeof deltas / sizeof deltas[0]; i++) {
        turn(&(Walked){slot_root, item_total, false}, deltas[i]);
        uint32_t offset = scroll_of(slot_root)->offset;
        uint32_t index = engine.frame.index[kit_first_item(&engine, 0)];
        uint64_t digest = engine.frame.digest;
        kit_tick(&engine, start_time + (i + 1) * (uint64_t)rest_time);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, scroll_of(slot_root)->offset, offset);
        CHECK_EQ_U64(test, engine.frame.digest, digest);
        CHECK_EQ_U64(test, engine.frame.index[kit_first_item(&engine, 0)], index);
        CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    }
}

static uint64_t flick(void) {
    uint64_t time = start_time;
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){100, 190, time});
    for (uint32_t i = 1; i <= more_items; i++) {
        time += move_time;
        kit_pointer_at(&engine, records_pointer_move, (KitPlace){100, 190 - i * 18, time});
        jui_engine_frame(&engine);
    }
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){100, 10, time});
    return time;
}

static void a_key_ends_a_glide(ctest_t *test) {
    one_list(item_total);
    uint64_t time = flick();
    CHECK(test, engine.drag.gliding);
    kit_key(&engine, key_home, 0);
    kit_tick(&engine, time + move_time);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, scroll_of(slot_root)->offset, 0);
}

static void a_glide_ends_at_the_end(ctest_t *test) {
    one_list(item_total);
    uint64_t time = flick();
    CHECK(test, engine.drag.gliding);
    engine.drag.speed *= 2;
    for (uint32_t i = 0; i < glide_frames && engine.drag.gliding; i++) {
        uint32_t before = scroll_of(slot_root)->offset;
        time += move_time;
        kit_tick(&engine, time);
        jui_engine_frame(&engine);
        CHECK(test, scroll_of(slot_root)->offset >= before || !engine.drag.gliding);
        CHECK(test, view_is_filled(&(Walked){slot_root, item_total, false}));
    }
    CHECK(test, !engine.drag.gliding);
}

static void a_list_that_fits_in_a_page_that_scrolls_keeps_nothing(ctest_t *test) {
    static const uint32_t page[] = {slot_near, slot_far};
    start();
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, page, 2);
    put_list(slot_near, "near", "/near");
    put_list(slot_far, "far", "/far");
    put_item("Column");
    put_low_rows("/near");
    put_low_rows("/far");
    jui_engine_frame(&engine);
    turn(&(Walked){slot_root, 2, false}, far_away);
    CHECK_EQ_U64(test, scroll_of(slot_root)->offset, jui_scroll_limit(scroll_of(slot_root)));
    CHECK_EQ_U64(test, jui_scroll_limit(scroll_of(slot_far)), 0);
    CHECK_EQ_U64(test, scroll_of(slot_far)->offset, 0);
    CHECK_EQ_U64(test, engine.frame.count[kit_node_of(&engine, slot_far)], few_items);
    CHECK_EQ_U64(test, engine.item_states.count, 1);
}

CTEST_SUITE("anchor",
            { "every_uneven_item_comes_by", every_uneven_item_comes_by },
            { "a_list_across_keeps_the_same_rules", a_list_across_keeps_the_same_rules },
            { "rows_of_one_to_three_lines_come_by", rows_of_one_to_three_lines_come_by },
            { "they_come_by_with_the_focus_out_of_view", they_come_by_with_the_focus_out_of_view },
            { "two_lists_of_one_template_have_their_own_heights", two_lists_of_one_template_have_their_own_heights },
            { "items_put_in_front_leave_the_picture", items_put_in_front_leave_the_picture },
            { "a_low_first_item_does_not_shift_the_offset", a_low_first_item_does_not_shift_the_offset },
            { "a_way_back_right_after_the_end_is_not_lost", a_way_back_right_after_the_end_is_not_lost },
            { "a_child_named_many_times_has_many_places", a_child_named_many_times_has_many_places },
            { "fewer_items_fill_the_view", fewer_items_fill_the_view },
            { "a_list_emptied_and_filled_again_starts_at_its_top", a_list_emptied_and_filled_again_starts_at_its_top },
            { "a_way_up_lays_out_twice_at_most", a_way_up_lays_out_twice_at_most },
            { "a_list_at_rest_asks_for_no_frame", a_list_at_rest_asks_for_no_frame },
            { "a_key_ends_a_glide", a_key_ends_a_glide },
            { "a_glide_ends_at_the_end", a_glide_ends_at_the_end },
            { "a_list_that_fits_in_a_page_that_scrolls_keeps_nothing", a_list_that_fits_in_a_page_that_scrolls_keeps_nothing })
