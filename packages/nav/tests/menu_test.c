#include "ctest/ctest.h"
#include "core/host/host.h"
#include "kit.h"
#include "packages/nav/src/catalog.h"
#include "theme/theme_axes.h"

enum {
    icon_account_index = 0,
    icon_warning_index = 58,
    icon_local_bar_index = 62,
    icon_warning_enum = 59,
    icon_local_bar_enum = 60,
    icon_unknown_enum = 61,
    icon_error_index = 14,
    error_pill = sdk_box_button_primary | sdk_variant_error << sdk_variant_shift,
    warning_badge_style = sdk_style_badge | sdk_tone_warning << sdk_text_tone_shift,
    error_badge_style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift
};

static void a_warning_count_is_not_red(ctest_t *test) {
    uint32_t kids[] = {2};
    (void)kit_drawer_scene(400, false);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "For you", "b", 26);
    kit_set_text(2, nav_nav_item_badge, "3");
    kit_set_bound(2, nav_nav_item_mark, "/mark");
    kit_put_data("/mark", "warning");
    jui_engine_frame(&kit_engine);
    uint32_t node = kit_node_for(2);
    const JuiDraw *badge = kit_find_text(node, "3");
    uint32_t edge = sdk_left(kit_engine.frame.point[node]) + sdk_width(kit_engine.frame.size[node]) - jui_host_token(sdk_token_control_padding);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, kit_find_rect(node, error_pill) == 0);
    CHECK(test, badge != 0 && (badge->style & sdk_pack_mask) == warning_badge_style);
    CHECK(test, badge != 0 && sdk_left(badge->point) + sdk_width(badge->size) == edge);
    CHECK(test, kit_description_is(node, "3, needs you"));
    kit_put_data("/mark", "none");
    jui_engine_frame(&kit_engine);
    node = kit_node_for(2);
    CHECK(test, kit_find_rect(node, error_pill) != 0);
    CHECK(test, kit_description_is(node, "3"));
}

static void check_mark_icon(ctest_t *test, uint32_t slot, uint32_t icon, uint32_t tone) {
    uint32_t node = kit_node_for(slot);
    const JuiDraw *found = kit_find_icon(node, icon);
    CHECK(test, found != 0 && (found->style & sdk_text_tones) == tone << sdk_text_tone_shift);
}

static void a_mark_without_a_number_is_a_sign(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4};
    (void)kit_drawer_scene(400, false);
    kit_set_children(1, kids, 3);
    kit_add_item(2, "Warn", "b", 26);
    kit_set_num(2, nav_nav_item_mark, nav_nav_item_mark_warning);
    kit_add_item(3, "Broken", "c", 26);
    kit_set_num(3, nav_nav_item_mark, nav_nav_item_mark_error);
    kit_add_item(4, "Both", "d", 26);
    kit_set_num(4, nav_nav_item_mark, nav_nav_item_mark_error);
    kit_set_text(4, nav_nav_item_badge, "2");
    jui_engine_frame(&kit_engine);
    check_mark_icon(test, 2, icon_warning_index, sdk_tone_warning);
    CHECK(test, kit_description_is(kit_node_for(2), "needs you"));
    check_mark_icon(test, 3, icon_error_index, sdk_tone_error);
    CHECK(test, kit_description_is(kit_node_for(3), "trouble"));
    const JuiDraw *both = kit_find_icon(kit_node_for(4), icon_error_index);
    const JuiDraw *pill = kit_find_rect(kit_node_for(4), error_pill);
    CHECK(test, both != 0 && pill != 0 && sdk_left(both->point) + sdk_width(both->size) < sdk_left(pill->point));
    CHECK(test, kit_description_is(kit_node_for(4), "2, trouble"));
}

static void an_unknown_mark_draws_the_plain_entry(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)kit_drawer_scene(400, false);
    kit_set_children(1, kids, 2);
    kit_add_item(2, "Odd", "b", 26);
    kit_set_bound(2, nav_nav_item_mark, "/mark");
    kit_add_item(3, "Four", "c", 26);
    kit_set_num(3, nav_nav_item_mark, 99);
    kit_set_text(3, nav_nav_item_badge, "4");
    kit_put_data("/mark", "urgent");
    jui_engine_frame(&kit_engine);
    CHECK(test, kit_find_icon(kit_node_for(2), icon_warning_index) == 0 && kit_find_icon(kit_node_for(2), icon_error_index) == 0);
    CHECK(test, kit_find_rect(kit_node_for(2), error_pill) == 0 && kit_description_is(kit_node_for(2), 0));
    CHECK(test, kit_find_rect(kit_node_for(3), error_pill) != 0 && kit_description_is(kit_node_for(3), "4"));
}

static void a_long_label_ends_before_the_mark(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)kit_drawer_scene(400, false);
    kit_set_children(1, kids, 2);
    kit_add_item(2, "A label that is much longer than any drawer is wide, whatever its letters are", "b", 26);
    kit_set_num(2, nav_nav_item_mark, 2);
    kit_set_text(2, nav_nav_item_badge, "3");
    kit_add_item(3, "A label that is much longer than any drawer is wide, whatever its letters are", "c", 26);
    kit_set_num(3, nav_nav_item_mark, 2);
    jui_engine_frame(&kit_engine);
    const JuiDraw *count = kit_find_text(kit_node_for(2), "3");
    const JuiDraw *sign = kit_find_icon(kit_node_for(3), icon_warning_index);
    CHECK(test, count != 0 && sign != 0);
    if (count != 0 && sign != 0) {
        CHECK(test, kit_words_end(kit_node_for(2), count) < sdk_left(count->point));
        CHECK(test, kit_words_end(kit_node_for(3), sign) < sdk_left(sign->point));
    }
}

static void check_dense_for(ctest_t *test, uint32_t density) {
    uint32_t kids[] = {2, 3, 4, 5};
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density));
    (void)kit_drawer_scene(500, true);
    kit_set_children(1, kids, 4);
    kit_add_item(2, "One", "a", 21);
    kit_add_item(3, "Two", "b", 21);
    kit_add_basic(4, "Text");
    kit_set_named_text(4, "text", "Office");
    kit_add_item(5, "Team", "c", 21);
    jui_engine_frame(&kit_engine);
    uint32_t height = jui_host_token(sdk_token_control_height);
    uint32_t gap = jui_host_token(sdk_token_gap);
    uint32_t one = kit_node_for(2);
    uint32_t two = kit_node_for(3);
    uint32_t office = kit_node_for(4);
    uint32_t team = kit_node_for(5);
    CHECK_EQ_U64(test, sdk_height(kit_engine.frame.size[one]), height);
    CHECK_EQ_U64(test, sdk_height(kit_engine.frame.size[two]), height);
    CHECK_EQ_U64(test, sdk_top(kit_engine.frame.point[two]) - (sdk_top(kit_engine.frame.point[one]) + height), gap / 2);
    CHECK_EQ_U64(test, sdk_top(kit_engine.frame.point[office]) - (sdk_top(kit_engine.frame.point[two]) + height), gap);
    CHECK_EQ_U64(test, sdk_top(kit_engine.frame.point[team]) - (sdk_top(kit_engine.frame.point[office]) + sdk_height(kit_engine.frame.size[office])), gap / 2);
    const JuiDraw *mark_rect = kit_find_rect(one, sdk_box_mark);
    CHECK(test, mark_rect != 0 && sdk_height(mark_rect->size) == height);
}

static void dense_entries_are_one_control_high(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    check_dense_for(test, JUI_THEME_DENSITY_COMFORTABLE);
    check_dense_for(test, JUI_THEME_DENSITY_TOUCH);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void the_foot_stands_at_the_end_and_follows_when_it_is_low(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4, 5};
    (void)kit_drawer_scene(500, true);
    kit_set_children(1, kids, 4);
    kit_add_item(2, "First", "a", 21);
    kit_add_item(3, "Vera", "v", 34);
    kit_set_flag(3, nav_nav_item_foot, true);
    kit_add_item(4, "Second", "b", 21);
    kit_add_item(5, "Add", "add", 2);
    kit_set_flag(5, nav_nav_item_foot, true);
    jui_engine_frame(&kit_engine);
    uint32_t pad = jui_host_token(sdk_token_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    CHECK(test, sdk_top(kit_engine.frame.point[kit_node_for(2)]) < sdk_top(kit_engine.frame.point[kit_node_for(4)]));
    uint32_t others_end = sdk_top(kit_engine.frame.point[kit_node_for(4)]) + sdk_height(kit_engine.frame.size[kit_node_for(4)]);
    CHECK(test, others_end + gap < sdk_top(kit_engine.frame.point[kit_node_for(3)]));
    CHECK_EQ_U64(test, sdk_top(kit_engine.frame.point[kit_node_for(5)]) + sdk_height(kit_engine.frame.size[kit_node_for(5)]), 500 - pad);
    CHECK(test, kit_has_a11y_flag(kit_node_for(1), sdk_a11y_drawn_order));
    kit_set_viewport(400, 120);
    jui_engine_frame(&kit_engine);
    uint32_t second_end = sdk_top(kit_engine.frame.point[kit_node_for(4)]) + sdk_height(kit_engine.frame.size[kit_node_for(4)]);
    CHECK_EQ_U64(test, sdk_top(kit_engine.frame.point[kit_node_for(3)]), second_end + gap / 2);
}

static void a_badge_from_before_is_drawn_as_before(ctest_t *test) {
    uint32_t root[] = {1};
    uint32_t kids[] = {2};
    kit_setup_tree(400, 200);
    kit_add_basic(0, "Column");
    kit_set_children(0, root, 1);
    kit_add_nav(1, nav_nav_bar);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "Inbox", "inbox", 26);
    kit_set_text(2, nav_nav_item_badge, "3");
    jui_engine_frame(&kit_engine);
    uint32_t node = kit_node_for(2);
    const JuiDraw *pill = kit_find_rect(node, error_pill);
    const JuiDraw *digits = kit_find_text(node, "3");
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, pill != 0 && digits != 0);
    CHECK(test, digits != 0 && (digits->style & sdk_pack_mask) == error_badge_style);
    CHECK(test, kit_description_is(node, "3"));
}

static void a_bar_item_draws_the_glass_sign(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4, 5, 6};
    (void)kit_drawer_scene(400, false);
    kit_set_children(1, kids, 5);
    kit_add_item(2, "Bar", "bar", icon_local_bar_enum);
    kit_add_item(3, "Warn", "warn", icon_warning_enum);
    kit_add_item(4, "Account", "account", 1);
    kit_add_item(5, "Plain", "plain", 0);
    kit_add_item(6, "Unknown", "unknown", icon_unknown_enum);
    jui_engine_frame(&kit_engine);
    CHECK(test, kit_find_icon(kit_node_for(2), icon_local_bar_index) != 0);
    CHECK(test, kit_find_icon(kit_node_for(3), icon_warning_index) != 0);
    CHECK(test, kit_find_icon(kit_node_for(4), icon_account_index) != 0);
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        CHECK(test, draw->kind != jui_draw_icon || (draw->node != kit_node_for(5) && draw->node != kit_node_for(6)));
    }
}

CTEST_SUITE("menu",
            { "a_bar_item_draws_the_glass_sign", a_bar_item_draws_the_glass_sign },
            { "a_warning_count_is_not_red", a_warning_count_is_not_red },
            { "a_mark_without_a_number_is_a_sign", a_mark_without_a_number_is_a_sign },
            { "an_unknown_mark_draws_the_plain_entry", an_unknown_mark_draws_the_plain_entry },
            { "a_long_label_ends_before_the_mark", a_long_label_ends_before_the_mark },
            { "dense_entries_are_one_control_high", dense_entries_are_one_control_high },
            { "the_foot_stands_at_the_end_and_follows_when_it_is_low", the_foot_stands_at_the_end_and_follows_when_it_is_low },
            { "a_badge_from_before_is_drawn_as_before", a_badge_from_before_is_drawn_as_before })
