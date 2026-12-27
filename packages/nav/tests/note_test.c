#include <string.h>

#include "ctest/ctest.h"
#include "core/frame/names.h"
#include "core/host/host.h"
#include "kit.h"
#include "packages/nav/src/catalog.h"

enum {
    icon_home_enum = 21,
    icon_account_enum = 1,
    note_style = sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift,
    drawer_height = 500
};

static const JuiDraw *drawer_note_draw(uint32_t drawer) {
    return kit_any_text(drawer);
}

static bool row_text_is(uint32_t node, const char *wanted) {
    const JuiA11yRows *rows = &kit_engine.frame.a11y_rows;
    for (uint32_t i = 0; i < rows->count; i++) {
        const JuiA11yRow *entry = &rows->rows[i];
        if (entry->node != node || entry->role != sdk_role_text) {
            continue;
        }
        JuiBytes bytes = jui_frame_name(&kit_engine, entry->node, entry->text_offset, entry->text_length);
        return bytes.length == strlen(wanted) && memcmp(bytes.bytes, wanted, bytes.length) == 0;
    }
    return false;
}

static bool has_ellipsis_end(const JuiDraw *draw) {
    static const uint8_t dots[] = {0xE2, 0x80, 0xA6};
    JuiBytes bytes = jui_engine_draw_text(&kit_engine, draw);
    return bytes.length >= sizeof dots && memcmp(bytes.bytes + bytes.length - sizeof dots, dots, sizeof dots) == 0;
}

static bool has_any_icon(uint32_t node) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        if (kit_engine.frame.draws[i].node == node && kit_engine.frame.draws[i].kind == jui_draw_icon) {
            return true;
        }
    }
    return false;
}

static void check_note_below_foot(ctest_t *test, uint32_t drawer, uint32_t vera) {
    const JuiDraw *note = drawer_note_draw(drawer);
    const JuiDraw *first_word = kit_find_text(kit_node_for(2), "First");
    const JuiDraw *vera_word = kit_find_text(vera, "Vera");
    uint32_t pad = jui_host_token(sdk_token_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    CHECK(test, note != 0 && first_word != 0 && vera_word != 0);
    if (note == 0 || first_word == 0 || vera_word == 0) {
        return;
    }
    CHECK_EQ_U64(test, note->style & sdk_pack_mask, note_style);
    CHECK_EQ_U64(test, sdk_left(note->point), sdk_left(first_word->point));
    CHECK_EQ_U64(test, sdk_left(note->point), sdk_left(vera_word->point));
    CHECK_EQ_U64(test, sdk_top(note->point) + sdk_height(note->size), drawer_height - pad);
    CHECK_EQ_U64(test, sdk_top(note->point), sdk_top(kit_engine.frame.point[vera]) + sdk_height(kit_engine.frame.size[vera]) + gap);
}

static void a_drawer_note_stands_below_the_foot_entries(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 2);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_add_item(3, "Vera", "v", icon_account_enum);
    kit_set_flag(3, nav_nav_item_foot, true);
    kit_set_text(1, nav_drawer_note, "Vera Owner");
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    check_note_below_foot(test, kit_node_for(1), kit_node_for(3));
    CHECK(test, row_text_is(kit_node_for(1), "Vera Owner"));
    CHECK(test, kit_has_a11y_flag(kit_node_for(1), sdk_a11y_drawn_order));
}

static void a_drawer_note_follows_when_the_window_is_low(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)kit_drawer_scene(100, true);
    kit_set_children(1, kids, 2);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_add_item(3, "Vera", "v", icon_account_enum);
    kit_set_flag(3, nav_nav_item_foot, true);
    kit_set_text(1, nav_drawer_note, "Vera Owner");
    jui_engine_frame(&kit_engine);
    uint32_t drawer = kit_node_for(1);
    uint32_t vera = kit_node_for(3);
    const JuiDraw *note = drawer_note_draw(drawer);
    uint32_t pad = jui_host_token(sdk_token_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    CHECK(test, note != 0);
    if (note != 0) {
        CHECK_EQ_U64(test, sdk_top(note->point), sdk_top(kit_engine.frame.point[vera]) + sdk_height(kit_engine.frame.size[vera]) + gap);
        CHECK_EQ_U64(test, sdk_height(kit_engine.frame.size[drawer]), sdk_top(note->point) + sdk_height(note->size) + pad);
    }
}

static void check_alone_left(ctest_t *test, bool bottom) {
    const JuiDraw *note = drawer_note_draw(kit_node_for(1));
    const JuiDraw *word = kit_find_text(kit_node_for(2), "Plain");
    CHECK(test, note != 0 && word != 0);
    if (note == 0 || word == 0) {
        return;
    }
    CHECK_EQ_U64(test, sdk_left(note->point), sdk_left(word->point));
    if (bottom) {
        CHECK_EQ_U64(test, sdk_top(note->point) + sdk_height(note->size), drawer_height - jui_host_token(sdk_token_padding));
    }
}

static void a_drawer_note_without_foot_stands_alone_and_aligns(ctest_t *test) {
    uint32_t kids[] = {2};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "Plain", "a", 0);
    kit_set_text(1, nav_drawer_note, "Signed in");
    jui_engine_frame(&kit_engine);
    check_alone_left(test, true);
    CHECK(test, !kit_has_a11y_flag(kit_node_for(1), sdk_a11y_drawn_order));
    kit_set_text_scale(200);
    jui_engine_frame(&kit_engine);
    check_alone_left(test, false);
    kit_set_text_scale(100);
}

static void a_drawer_note_without_foot_keeps_a_gap_when_low(ctest_t *test) {
    uint32_t kids[] = {2};
    (void)kit_drawer_scene(60, true);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "Plain", "a", icon_home_enum);
    kit_set_text(1, nav_drawer_note, "Signed in");
    jui_engine_frame(&kit_engine);
    uint32_t item = kit_node_for(2);
    const JuiDraw *note = drawer_note_draw(kit_node_for(1));
    CHECK(test, note != 0);
    if (note != 0) {
        uint32_t end = sdk_top(kit_engine.frame.point[item]) + sdk_height(kit_engine.frame.size[item]);
        CHECK_EQ_U64(test, sdk_top(note->point), end + jui_host_token(sdk_token_gap));
    }
}

static void an_empty_or_missing_drawer_note_changes_nothing(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 2);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_add_item(3, "Vera", "v", icon_account_enum);
    kit_set_flag(3, nav_nav_item_foot, true);
    jui_engine_frame(&kit_engine);
    uint32_t drawer = kit_node_for(1);
    uint32_t vera = kit_node_for(3);
    SdkSize size = kit_engine.frame.size[drawer];
    SdkPoint vera_point = kit_engine.frame.point[vera];
    uint32_t draws = kit_engine.frame.draw_count;
    uint32_t rows = kit_engine.frame.a11y_rows.count;
    kit_set_text(1, nav_drawer_note, "");
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_engine.frame.size[kit_node_for(1)], size);
    CHECK_EQ_U64(test, kit_engine.frame.point[kit_node_for(3)], vera_point);
    CHECK_EQ_U64(test, kit_engine.frame.draw_count, draws);
    CHECK_EQ_U64(test, kit_engine.frame.a11y_rows.count, rows);
    CHECK(test, drawer_note_draw(kit_node_for(1)) == 0);
}

static void a_long_drawer_note_stops_at_two_lines_and_is_told_whole(ctest_t *test) {
    static const char whole[] = "Vera Alexandrova Owner and shift manager at the lantern room downtown";
    uint32_t kids[] = {2};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_set_text(1, nav_drawer_note, whole);
    jui_engine_frame(&kit_engine);
    uint32_t drawer = kit_node_for(1);
    const JuiDraw *note = drawer_note_draw(drawer);
    uint32_t cap = jui_host_token(sdk_token_line_height_caption) * 2;
    CHECK(test, note != 0);
    if (note != 0) {
        CHECK(test, sdk_height(note->size) <= cap);
        CHECK(test, has_ellipsis_end(note));
    }
    CHECK(test, row_text_is(drawer, whole));
}

static void a_heading_mark_in_drawer_note_stays_literal(ctest_t *test) {
    uint32_t kids[] = {2};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_set_text(1, nav_drawer_note, "## Signed in");
    jui_engine_frame(&kit_engine);
    uint32_t drawer = kit_node_for(1);
    const JuiDraw *note = kit_find_text(drawer, "## Signed in");
    CHECK(test, note != 0 && (note->style & sdk_pack_mask) == note_style);
    CHECK(test, row_text_is(drawer, "## Signed in"));
}

static void check_divider_and_icon_after_foot(ctest_t *test, const char *note_text) {
    uint32_t kids[] = {2, 3, 4, 5};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 4);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_add_item(3, "Vera", "v", icon_account_enum);
    kit_set_flag(3, nav_nav_item_foot, true);
    kit_add_basic(4, "Divider");
    kit_add_basic(5, "Icon");
    kit_set_named_text(5, "name", "home");
    if (note_text != 0) {
        kit_set_text(1, nav_drawer_note, note_text);
    }
    jui_engine_frame(&kit_engine);
    uint32_t drawer = kit_node_for(1);
    uint32_t divider = kit_node_for(4);
    uint32_t icon = kit_node_for(5);
    CHECK(test, kit_find_rect(divider, sdk_box_divider) != 0 && kit_any_text(divider) == 0);
    CHECK(test, has_any_icon(icon) && kit_any_text(icon) == 0);
    CHECK(test, kit_find_text(drawer, "1") == 0 && kit_find_text(drawer, "21") == 0);
    CHECK(test, note_text != 0 ? kit_find_text(drawer, note_text) != 0 : drawer_note_draw(drawer) == 0);
}

static void divider_and_icon_after_foot_stay_line_and_sign(ctest_t *test) {
    check_divider_and_icon_after_foot(test, 0);
    check_divider_and_icon_after_foot(test, "Vera");
}

static void a_text_after_foot_stays_a_text_child(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4};
    (void)kit_drawer_scene(drawer_height, true);
    kit_set_children(1, kids, 3);
    kit_add_item(2, "First", "a", icon_home_enum);
    kit_add_item(3, "Vera", "v", icon_account_enum);
    kit_set_flag(3, nav_nav_item_foot, true);
    kit_add_text(4, "Office");
    jui_engine_frame(&kit_engine);
    CHECK(test, kit_find_text(kit_node_for(4), "Office") != 0);
    CHECK(test, drawer_note_draw(kit_node_for(1)) == 0);
}

static void a_rail_ignores_the_drawer_note_slot(ctest_t *test) {
    uint32_t root[] = {1};
    uint32_t kids[] = {2};
    kit_setup_tree(400, drawer_height);
    kit_add_basic(0, "Row");
    kit_set_children(0, root, 1);
    kit_add_nav(1, nav_navigation_rail);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "Home", "a", icon_home_enum);
    kit_set_text(1, nav_drawer_note, "Ignored");
    jui_engine_frame(&kit_engine);
    CHECK(test, drawer_note_draw(kit_node_for(1)) == 0);
}

CTEST_SUITE("note",
            { "a_drawer_note_stands_below_the_foot_entries", a_drawer_note_stands_below_the_foot_entries },
            { "a_drawer_note_follows_when_the_window_is_low", a_drawer_note_follows_when_the_window_is_low },
            { "a_drawer_note_without_foot_stands_alone_and_aligns", a_drawer_note_without_foot_stands_alone_and_aligns },
            { "a_drawer_note_without_foot_keeps_a_gap_when_low", a_drawer_note_without_foot_keeps_a_gap_when_low },
            { "an_empty_or_missing_drawer_note_changes_nothing", an_empty_or_missing_drawer_note_changes_nothing },
            { "a_long_drawer_note_stops_at_two_lines_and_is_told_whole", a_long_drawer_note_stops_at_two_lines_and_is_told_whole },
            { "a_heading_mark_in_drawer_note_stays_literal", a_heading_mark_in_drawer_note_stays_literal },
            { "divider_and_icon_after_foot_stay_line_and_sign", divider_and_icon_after_foot_stay_line_and_sign },
            { "a_text_after_foot_stays_a_text_child", a_text_after_foot_stays_a_text_child },
            { "a_rail_ignores_the_drawer_note_slot", a_rail_ignores_the_drawer_note_slot })
