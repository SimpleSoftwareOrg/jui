#include <stdio.h>
#include <string.h>

#include "core/host/host.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_words,
    slot_list,
    slot_row,
    slot_button,
    slot_label,
    slot_card,
    slot_head,
    view_width = 300,
    view_height = 200,
    low_height = 140,
    desk_width = 320,
    desk_height = 480,
    room = 8,
    narrow_from = 200,
    narrow_to = 400,
    words_most = 60,
    words_few = 40,
    words_five_lines = 35,
    words_six_lines = 36,
    tall_copies = 12,
    far_down = 5000,
    edge = 9,
    strip = 7
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static char words[words_most * 4 + 1];

static void screen(uint32_t profile, const char *root) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_preferences(&engine, records_motion_full, profile);
    kit_component(&engine, slot_root, "root", root);
    kit_component(&engine, slot_words, "words", "Text");
    kit_text(&engine, slot_words, "text", "words");
}

static void repeated(uint32_t slot, uint32_t child, uint32_t count) {
    uint32_t children[words_most];
    for (uint32_t i = 0; i < count; i++) {
        children[i] = child;
    }
    kit_children(&engine, slot, children, count);
}

static void say(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        memcpy(words + i * 4, "one ", 4);
    }
    words[count * 4] = 0;
    kit_text(&engine, slot_words, "text", words);
    jui_engine_frame(&engine);
}

static SdkSize size_of(uint32_t slot) {
    return engine.frame.size[kit_node_of(&engine, slot)];
}

static uint32_t limit(void) {
    return engine.frame.scroll_count > 0 ? jui_scroll_limit(&engine.frame.scrolls[0]) : 0;
}

static void buttons(void) {
    kit_component(&engine, slot_button, "button", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Button");
}

static void only_a_page_that_overflows_gives_room(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    repeated(slot_root, slot_words, 4);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, limit(), 0);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width);
    uint32_t height = jui_frame_reach(&engine.frame, 0, sdk_axis_vertical);
    kit_viewport(&engine, view_width, height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, limit(), 0);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width);
    kit_viewport(&engine, view_width, height - 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, limit(), 1);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width - room);
    CHECK_EQ_U64(test, sdk_width(engine.frame.scrolls[0].rect.size), view_width);
}

static void a_touch_page_keeps_its_width(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_android, records_scroll_ios};
    for (uint32_t i = 0; i < 2; i++) {
        screen(profiles[i], "Column");
        repeated(slot_root, slot_words, words_most);
        jui_engine_frame(&engine);
        CHECK(test, limit() > 0);
        CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width);
    }
}

static void every_width_has_one_answer(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    repeated(slot_root, slot_words, 1);
    say(words_most);
    uint32_t changes = 0;
    bool before = true;
    for (uint32_t width = narrow_from; width <= narrow_to; width++) {
        kit_viewport(&engine, width, low_height);
        jui_engine_frame(&engine);
        bool bar = limit() > 0;
        CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), bar ? width - room : width);
        changes += bar != before ? 1 : 0;
        before = bar;
        uint64_t digest = engine.frame.digest;
        say(words_most);
        CHECK_EQ_U64(test, engine.frame.digest, digest);
    }
    CHECK_EQ_U64(test, changes, 1);
}

static uint32_t words_height(uint32_t width, uint32_t count) {
    screen(records_scroll_android, "Column");
    kit_viewport(&engine, width, view_height);
    repeated(slot_root, slot_words, 1);
    say(count);
    return sdk_height(size_of(slot_words));
}

static uint32_t width_where_the_bar_costs_a_line(void) {
    uint32_t width = narrow_from;
    while (width < narrow_to && words_height(width, words_few) == words_height(width - room, words_few)) {
        width++;
    }
    return width;
}

static void stays(ctest_t *test, uint32_t width, bool bar) {
    for (uint32_t i = 0; i < 4; i++) {
        say(words_few);
        CHECK_EQ_U64(test, limit() > 0, bar);
        CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), bar ? width - room : width);
    }
}

static void a_page_that_fits_only_at_full_width_stays_there(ctest_t *test) {
    uint32_t width = width_where_the_bar_costs_a_line();
    CHECK(test, width < narrow_to);
    uint32_t height = words_height(width, words_few);
    screen(records_scroll_desktop, "Column");
    kit_viewport(&engine, width, height);
    repeated(slot_root, slot_words, 1);
    say(words_most);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), width - room);
    stays(test, width, false);
    kit_viewport(&engine, width, height - 1);
    stays(test, width, true);
    kit_viewport(&engine, width, height);
    stays(test, width, false);
}

static bool restored(void) {
    static JuiSnapshotState state;
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry = {0};
    bool good = jui_snapshot_find(log, &offset, &state) == jui_snapshot_ok;
    while (good && entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry)) {
        good = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    return good;
}

static void page_on(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, (const uint32_t[]){slot_words}, 1);
    kit_component(target, slot_words, "words", "Text");
    kit_text(target, slot_words, "text", words);
}

static void a_snapshot_lays_the_page_out_the_same(ctest_t *test) {
    uint32_t width = width_where_the_bar_costs_a_line();
    uint32_t height = words_height(width, words_five_lines);
    screen(records_scroll_desktop, "Column");
    kit_viewport(&engine, width, height);
    repeated(slot_root, slot_words, 1);
    say(words_six_lines);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), width - room);
    say(words_five_lines);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), width - room);
    page_on(&twin);
    CHECK(test, restored());
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, sdk_width(twin.frame.size[kit_node_of(&twin, slot_words)]), width - room);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static bool measured_twice(void) {
    return engine.frame.again[kit_node_of(&engine, slot_words)] == 0;
}

static void only_the_change_is_measured_twice(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    buttons();
    kit_component(&engine, slot_list, "list", "List");
    kit_children(&engine, slot_root, (const uint32_t[]){slot_words, slot_list}, 2);
    repeated(slot_list, slot_button, 12);
    jui_engine_frame(&engine);
    CHECK(test, limit() > 0);
    CHECK(test, measured_twice());
    for (uint32_t i = 0; i < 4; i++) {
        kit_scroll(&engine, 100, view_height / 2, 9);
        jui_engine_frame(&engine);
        CHECK(test, !measured_twice());
        CHECK_EQ_U64(test, sdk_width(engine.frame.scrolls[0].rect.size), view_width);
    }
    repeated(slot_list, slot_button, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, limit(), 0);
    CHECK(test, measured_twice());
    kit_text(&engine, slot_words, "text", "other");
    jui_engine_frame(&engine);
    CHECK(test, !measured_twice());
}

static void a_growing_text_brings_the_bar_once(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    kit_viewport(&engine, view_width, 88);
    repeated(slot_root, slot_words, 1);
    uint32_t changes = 0;
    bool before = false;
    for (uint32_t count = 1; count < words_most; count++) {
        say(count);
        bool bar = limit() > 0;
        CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), bar ? view_width - room : view_width);
        changes += bar != before ? 1 : 0;
        before = bar;
    }
    CHECK_EQ_U64(test, changes, 1);
}

static void across(void) {
    buttons();
    kit_component(&engine, slot_row, "row", "List");
    kit_text(&engine, slot_row, "direction", "horizontal");
}

static void a_list_across_that_overflows_grows_by_the_bar(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    across();
    kit_children(&engine, slot_root, (const uint32_t[]){slot_row}, 1);
    repeated(slot_row, slot_button, 1);
    jui_engine_frame(&engine);
    uint32_t height = sdk_height(size_of(slot_row));
    repeated(slot_row, slot_button, 30);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.scroll_count, 1);
    CHECK_EQ_U64(test, sdk_height(size_of(slot_row)), height + room);
    CHECK_EQ_U64(test, sdk_height(size_of(slot_button)), height);
}

static void each_container_gives_its_own(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    across();
    kit_component(&engine, slot_list, "list", "List");
    kit_children(&engine, slot_root, (const uint32_t[]){slot_words, slot_list, slot_words}, 3);
    repeated(slot_list, slot_row, 20);
    repeated(slot_row, slot_button, 8);
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.scroll_count > 2);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_list)), view_width - room);
    uint32_t row = engine.frame.first[kit_node_of(&engine, slot_list)];
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, row);
    CHECK(test, scroll != 0 && sdk_width(scroll->rect.size) == view_width - room - room);
}

static void a_card_has_the_room_already(ctest_t *test) {
    screen(records_scroll_desktop, "Card");
    kit_component(&engine, slot_list, "body", "Column");
    kit_child_at(&engine, slot_root, "child", slot_list);
    repeated(slot_list, slot_words, 1);
    jui_engine_frame(&engine);
    uint32_t width = sdk_width(size_of(slot_words));
    repeated(slot_list, slot_words, words_most);
    jui_engine_frame(&engine);
    CHECK(test, limit() > 0);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), width);
}

static void the_bar_takes_only_its_strip(ctest_t *test) {
    screen(records_scroll_desktop, "Column");
    buttons();
    repeated(slot_root, slot_button, words_most);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_move, view_width - edge, view_height / 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.drag.bar.row, jui_row_none);
    kit_pointer(&engine, records_pointer_move, view_width - strip, view_height / 2);
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.bar.row != jui_row_none);
}

static void a_list_with_more_items_than_built_gives_room(ctest_t *test) {
    screen(records_scroll_desktop, "List");
    kit_template(&engine, slot_root, slot_words, "/items");
    kit_data_length(&engine, "/items", far_down);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width - room);
    kit_scroll(&engine, 100, 100, far_down);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_words)), view_width - room);
}

static void lower_parts(void) {
    screen(records_scroll_desktop, "Column");
    kit_viewport(&engine, desk_width, desk_height);
    buttons();
    kit_component(&engine, slot_row, "note", "Text");
    kit_text(&engine, slot_row, "text", "Note");
    kit_component(&engine, slot_card, "card", "Card");
    kit_child_at(&engine, slot_card, "child", slot_row);
    kit_component(&engine, slot_head, "head", "Text");
    kit_text(&engine, slot_head, "text", "## Orders");
}

static void lower_page(bool with_list) {
    static const uint32_t root_children[] = {slot_list, slot_button};
    uint32_t items[tall_copies + 2] = {slot_card, slot_head};
    for (uint32_t i = 0; i < tall_copies; i++) {
        items[i + 2] = slot_words;
    }
    lower_parts();
    kit_component(&engine, slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 1);
    kit_children(&engine, with_list ? slot_list : slot_root, items, tall_copies + 2);
    if (with_list) {
        kit_children(&engine, slot_root, root_children, 2);
    }
    say(words_most);
}

static void check_lower_height(ctest_t *test, uint32_t height, uint32_t head_height) {
    kit_viewport(&engine, desk_width, height);
    jui_engine_frame(&engine);
    uint64_t digest = engine.frame.digest;
    uint32_t first_head = sdk_height(size_of(slot_head));
    uint32_t next_top = sdk_top(engine.frame.point[kit_node_of(&engine, slot_head) + 1]);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, digest);
    CHECK_EQ_U64(test, first_head, head_height);
    CHECK_EQ_U64(test, sdk_height(size_of(slot_head)), first_head);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[kit_node_of(&engine, slot_head) + 1]), next_top);
}

static void a_lower_window_is_right_in_its_first_frame(ctest_t *test) {
    static const uint32_t heights[] = {470, 400, 338, 300, 480};
    for (uint32_t kind = 0; kind < 2; kind++) {
        lower_page(kind != 0);
        uint32_t head_height = sdk_height(size_of(slot_head));
        for (uint32_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
            check_lower_height(test, heights[i], head_height);
        }
    }
}

static void heading_first_page(const char *kind) {
    static const uint32_t root_children[] = {slot_card, slot_list};
    uint32_t items[tall_copies + 1] = {slot_head};
    for (uint32_t i = 0; i < tall_copies; i++) {
        items[i + 1] = slot_words;
    }
    lower_parts();
    kit_component(&engine, slot_list, "list", kind);
    kit_number(&engine, slot_list, "weight", 1);
    kit_children(&engine, slot_list, items, tall_copies + 1);
    kit_children(&engine, slot_root, root_children, 2);
    say(words_most);
}

static void a_heading_first_in_a_part_that_scrolls_stands_still(ctest_t *test) {
    static const uint32_t heights[] = {480, 470, 400, 300, 480};
    static const char *const kinds[] = {"List", "Column"};
    for (uint32_t kind = 0; kind < 2; kind++) {
        heading_first_page(kinds[kind]);
        uint32_t head_height = sdk_height(size_of(slot_head));
        for (uint32_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
            check_lower_height(test, heights[i], head_height);
        }
    }
}

static void a_heading_past_a_scrolled_first_item_keeps_its_space(ctest_t *test) {
    lower_page(true);
    kit_preferences(&engine, records_motion_full, records_scroll_android);
    jui_engine_frame(&engine);
    uint32_t head_height = sdk_height(size_of(slot_head));
    uint32_t step = sdk_height(size_of(slot_card)) + sdk_token(sdk_token_gap) + 1;
    kit_scroll(&engine, desk_width / 2, desk_height / 2, (int32_t)step);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_list);
    uint32_t head = kit_node_of(&engine, slot_head);
    CHECK(test, head != UINT32_MAX);
    CHECK_EQ_U64(test, engine.frame.first[list], head);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[head]), head_height);
}

CTEST_SUITE("gutter",
            {"only_a_page_that_overflows_gives_room", only_a_page_that_overflows_gives_room},
            {"a_touch_page_keeps_its_width", a_touch_page_keeps_its_width},
            {"every_width_has_one_answer", every_width_has_one_answer},
            {"a_page_that_fits_only_at_full_width_stays_there", a_page_that_fits_only_at_full_width_stays_there},
            {"a_snapshot_lays_the_page_out_the_same", a_snapshot_lays_the_page_out_the_same},
            {"only_the_change_is_measured_twice", only_the_change_is_measured_twice},
            {"a_growing_text_brings_the_bar_once", a_growing_text_brings_the_bar_once},
            {"a_list_across_that_overflows_grows_by_the_bar", a_list_across_that_overflows_grows_by_the_bar},
            {"each_container_gives_its_own", each_container_gives_its_own},
            {"a_card_has_the_room_already", a_card_has_the_room_already},
            {"the_bar_takes_only_its_strip", the_bar_takes_only_its_strip},
            {"a_list_with_more_items_than_built_gives_room", a_list_with_more_items_than_built_gives_room},
            {"a_lower_window_is_right_in_its_first_frame", a_lower_window_is_right_in_its_first_frame},
            {"a_heading_first_in_a_part_that_scrolls_stands_still", a_heading_first_in_a_part_that_scrolls_stands_still},
            {"a_heading_past_a_scrolled_first_item_keeps_its_space", a_heading_past_a_scrolled_first_item_keeps_its_space})
