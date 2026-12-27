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
    bar_item_icon = 21,
    error_pill = sdk_box_button_primary | sdk_variant_error << sdk_variant_shift,
    warning_badge_style = sdk_style_badge | sdk_tone_warning << sdk_text_tone_shift,
    error_badge_style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift,
    chosen_word_style = sdk_style_chosen_caption | sdk_text_strong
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

static void add_five_bar(const char *route, const char *last_label) {
    uint32_t kids[] = {2, 3, 4, 5, 6};
    (void)kit_bar_scene(320, route);
    kit_set_children(1, kids, 5);
    kit_add_item(2, "One", "a", bar_item_icon);
    kit_add_item(3, "Alerts", "b", bar_item_icon);
    kit_add_item(4, "Longername", "c", bar_item_icon);
    kit_add_item(5, "Four", "d", bar_item_icon);
    kit_add_item(6, last_label, "e", bar_item_icon);
}

static void check_word_style(ctest_t *test, uint32_t slot, const char *label, uint32_t style) {
    const JuiDraw *word = kit_find_text(kit_node_for(slot), label);
    CHECK(test, word != 0 && (word->style & sdk_pack_mask) == style);
}

static void check_chosen_in(ctest_t *test, uint32_t kind, uint32_t route_slot) {
    uint32_t root[] = {1};
    uint32_t kids[] = {2, 3};
    kit_setup_tree(400, 200);
    kit_add_basic(0, kind == nav_nav_bar ? "Column" : "Row");
    kit_set_children(0, root, 1);
    kit_add_nav(1, kind);
    kit_set_text(1, route_slot, "a");
    kit_set_children(1, kids, 2);
    kit_add_item(2, "One", "a", bar_item_icon);
    kit_add_item(3, "Two", "b", bar_item_icon);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    check_word_style(test, 2, "One", kind == nav_nav_bar ? chosen_word_style : sdk_style_chosen_caption);
    check_word_style(test, 3, "Two", sdk_style_caption);
}

static void the_chosen_word_in_a_bar_is_semibold(ctest_t *test) {
    check_chosen_in(test, nav_nav_bar, nav_nav_bar_route);
}

static void the_chosen_word_in_a_rail_keeps_its_weight(ctest_t *test) {
    check_chosen_in(test, nav_navigation_rail, nav_navigation_rail_route);
}

static void check_only_slot(ctest_t *test, uint32_t kept, const char *const labels[]) {
    for (uint32_t i = 0; i < 5; i++) {
        CHECK(test, kit_any_text(kit_node_for(i + 2)) == 0);
        CHECK(test, (kit_find_text(kit_node_for(1), labels[i]) != 0) == (i + 2 == kept));
    }
}

static void check_places(ctest_t *test) {
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t node = kit_node_for(i + 2);
        CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[node]), 64 * i);
        CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[node]), 64);
    }
}

static void words_that_do_not_fit_leave_the_chosen_one(ctest_t *test) {
    const char *labels[] = {"One", "Alerts", "Longername", "Four", "Verylongentryname"};
    add_five_bar(0, labels[4]);
    kit_put_data("/route", "c");
    jui_engine_frame(&kit_engine);
    check_only_slot(test, 4, labels);
    check_places(test);
    const JuiDraw *middle = kit_find_text(kit_node_for(1), labels[2]);
    CHECK(test, middle != 0 && sdk_left(middle->point) == 160 - 10 * 8 / 2);
    kit_put_data("/route", "e");
    jui_engine_frame(&kit_engine);
    check_only_slot(test, 6, labels);
    check_places(test);
    const JuiDraw *last = kit_find_text(kit_node_for(1), labels[4]);
    CHECK(test, last != 0 && sdk_left(last->point) == 320 - jui_host_token(sdk_token_gap) / 2 - 17 * 8);
}

static void two_entries_of_one_route_show_one_word(ctest_t *test) {
    const char *labels[] = {"One", "Alerts", "Longername", "Four", "Verylongentryname"};
    add_five_bar(0, labels[4]);
    kit_add_item(6, labels[4], "c", bar_item_icon);
    kit_put_data("/route", "c");
    jui_engine_frame(&kit_engine);
    check_only_slot(test, 4, labels);
}

static void without_a_chosen_entry_only_icons(ctest_t *test) {
    add_five_bar("missing", "Five");
    jui_engine_frame(&kit_engine);
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t node = kit_node_for(i + 2);
        CHECK(test, kit_any_text(node) == 0);
        CHECK(test, kit_find_icon(node, bar_item_icon - 1) != 0);
        CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[node]), 320 / 5);
    }
}

static void a_bar_that_fits_has_all_words(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4};
    (void)kit_bar_scene(320, "a");
    kit_set_children(1, kids, 3);
    kit_add_item(2, "One", "a", bar_item_icon);
    kit_add_item(3, "Two", "b", bar_item_icon);
    kit_add_item(4, "Six", "c", bar_item_icon);
    jui_engine_frame(&kit_engine);
    check_word_style(test, 2, "One", chosen_word_style);
    check_word_style(test, 3, "Two", sdk_style_caption);
    check_word_style(test, 4, "Six", sdk_style_caption);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[kit_node_for(2)]), 320 / 3);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[kit_node_for(3)]), 320 / 3);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[kit_node_for(4)]), 320 / 3);
}

static void an_icon_alone_keeps_its_name_for_a_reader(ctest_t *test) {
    add_five_bar("a", "Five");
    kit_set_text(3, nav_nav_item_badge, "3");
    kit_set_num(3, nav_nav_item_mark, nav_nav_item_mark_warning);
    kit_set_num(6, nav_nav_item_mark, nav_nav_item_mark_error);
    jui_engine_frame(&kit_engine);
    uint32_t warned = kit_node_for(3);
    uint32_t broken = kit_node_for(6);
    CHECK(test, kit_find_text(warned, "Alerts") == 0);
    CHECK(test, kit_a11y_is(warned, sdk_role_link, "Alerts"));
    CHECK(test, kit_description_is(warned, "3, needs you"));
    CHECK(test, kit_find_text(broken, "Five") == 0);
    CHECK(test, kit_a11y_is(broken, sdk_role_link, "Five"));
    CHECK(test, kit_description_is(broken, "trouble"));
}

static void check_icon_line(ctest_t *test, uint32_t bar_height, uint32_t line_top) {
    CHECK_EQ_U64(test, sdk_height(kit_engine.frame.size[kit_node_for(1)]), bar_height);
    for (uint32_t i = 0; i < 5; i++) {
        const JuiDraw *icon = kit_find_icon(kit_node_for(i + 2), bar_item_icon - 1);
        CHECK(test, icon != 0 && sdk_top(icon->point) == line_top);
    }
}

static void icons_stand_on_one_line_whichever_is_chosen(ctest_t *test) {
    const char *routes[] = {"a", "c", "e", "missing"};
    add_five_bar(0, "Five");
    kit_put_data("/route", routes[0]);
    jui_engine_frame(&kit_engine);
    uint32_t bar_height = sdk_height(kit_engine.frame.size[kit_node_for(1)]);
    const JuiDraw *first = kit_find_icon(kit_node_for(2), bar_item_icon - 1);
    uint32_t line_top = first != 0 ? sdk_top(first->point) : 0;
    CHECK(test, first != 0);
    for (uint32_t i = 0; i < 4; i++) {
        kit_put_data("/route", routes[i]);
        jui_engine_frame(&kit_engine);
        check_icon_line(test, bar_height, line_top);
    }
}

static void a_bar_with_an_entry_without_icon_keeps_all_words(ctest_t *test) {
    add_five_bar("a", "Five");
    kit_set_num(3, nav_nav_item_icon, 0);
    jui_engine_frame(&kit_engine);
    for (uint32_t i = 0; i < 5; i++) {
        CHECK(test, kit_any_text(kit_node_for(i + 2)) != 0);
    }
}

static void the_choice_does_not_decide_whether_words_fit(ctest_t *test) {
    add_five_bar(0, "Five");
    kit_set_text(4, nav_nav_item_label, "Eightlet");
    kit_put_data("/route", "a");
    jui_engine_frame(&kit_engine);
    bool words = kit_any_text(kit_node_for(5)) != 0;
    kit_put_data("/route", "c");
    jui_engine_frame(&kit_engine);
    CHECK(test, (kit_any_text(kit_node_for(5)) != 0) == words);
}

static void check_inside(ctest_t *test, uint32_t slot) {
    uint32_t node = kit_node_for(slot);
    const JuiDraw *sign = kit_find_icon(node, icon_error_index);
    uint32_t end = sdk_left(kit_engine.frame.point[node]) + sdk_width(kit_engine.frame.size[node]);
    CHECK(test, sign != 0 && sdk_left(sign->point) + sdk_width(sign->size) <= end);
}

static void a_sign_stays_inside_its_entry(ctest_t *test) {
    add_five_bar("a", "Five");
    kit_set_num(5, nav_nav_item_mark, nav_nav_item_mark_error);
    kit_set_num(6, nav_nav_item_mark, nav_nav_item_mark_error);
    kit_set_text(6, nav_nav_item_badge, "123");
    jui_engine_frame(&kit_engine);
    check_inside(test, 5);
    check_inside(test, 6);
}

static bool has_whole_target(uint32_t node) {
    const JuiFrame *frame = &kit_engine.frame;
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].node == node) {
            return frame->targets[i].rect.point == frame->point[node] && frame->targets[i].rect.size == frame->size[node];
        }
    }
    return false;
}

static void every_entry_answers_in_its_whole_part(ctest_t *test) {
    add_five_bar("c", "Five");
    jui_engine_frame(&kit_engine);
    for (uint32_t i = 0; i < 5; i++) {
        CHECK(test, has_whole_target(kit_node_for(i + 2)));
    }
}

static void the_ground_of_an_entry_ends_above_the_word(ctest_t *test) {
    add_five_bar("c", "Five");
    jui_engine_frame(&kit_engine);
    const JuiDraw *word = kit_find_text(kit_node_for(1), "Longername");
    const JuiDraw *ground = kit_find_rect(kit_node_for(5), sdk_box_button_borderless);
    CHECK(test, word != 0 && ground != 0);
    CHECK(test, word != 0 && ground != 0 && sdk_top(ground->point) + sdk_height(ground->size) <= sdk_top(word->point));
}

static void entries_from_a_drawer_stand_right_at_once(ctest_t *test) {
    uint32_t side[] = {1};
    uint32_t foot[] = {7};
    uint32_t kids[] = {2, 3};
    kit_setup_tree(400, 200);
    kit_add_basic(0, "Column");
    kit_add_nav(1, nav_drawer);
    kit_add_nav(7, nav_nav_bar);
    kit_set_children(1, kids, 2);
    kit_set_children(7, kids, 2);
    kit_add_item(2, "One", "a", bar_item_icon);
    kit_add_item(3, "Two", "b", bar_item_icon);
    kit_set_children(0, side, 1);
    jui_engine_frame(&kit_engine);
    CHECK(test, kit_node_for(2) != UINT32_MAX);
    kit_set_children(0, foot, 1);
    jui_engine_frame(&kit_engine);
    uint32_t first = kit_engine.frame.size[kit_node_for(7)];
    kit_set_text(7, nav_nav_bar_route, "a");
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, first, kit_engine.frame.size[kit_node_for(7)]);
    CHECK_EQ_U64(test, kit_refused, 0);
}

CTEST_SUITE("menu",
            { "a_bar_item_draws_the_glass_sign", a_bar_item_draws_the_glass_sign },
            { "entries_from_a_drawer_stand_right_at_once", entries_from_a_drawer_stand_right_at_once },
            { "a_warning_count_is_not_red", a_warning_count_is_not_red },
            { "a_mark_without_a_number_is_a_sign", a_mark_without_a_number_is_a_sign },
            { "an_unknown_mark_draws_the_plain_entry", an_unknown_mark_draws_the_plain_entry },
            { "a_long_label_ends_before_the_mark", a_long_label_ends_before_the_mark },
            { "dense_entries_are_one_control_high", dense_entries_are_one_control_high },
            { "the_foot_stands_at_the_end_and_follows_when_it_is_low", the_foot_stands_at_the_end_and_follows_when_it_is_low },
            { "a_badge_from_before_is_drawn_as_before", a_badge_from_before_is_drawn_as_before },
            { "the_chosen_word_in_a_bar_is_semibold", the_chosen_word_in_a_bar_is_semibold },
            { "words_that_do_not_fit_leave_the_chosen_one", words_that_do_not_fit_leave_the_chosen_one },
            { "two_entries_of_one_route_show_one_word", two_entries_of_one_route_show_one_word },
            { "without_a_chosen_entry_only_icons", without_a_chosen_entry_only_icons },
            { "a_bar_that_fits_has_all_words", a_bar_that_fits_has_all_words },
            { "an_icon_alone_keeps_its_name_for_a_reader", an_icon_alone_keeps_its_name_for_a_reader },
            { "icons_stand_on_one_line_whichever_is_chosen", icons_stand_on_one_line_whichever_is_chosen },
            { "a_bar_with_an_entry_without_icon_keeps_all_words", a_bar_with_an_entry_without_icon_keeps_all_words },
            { "the_choice_does_not_decide_whether_words_fit", the_choice_does_not_decide_whether_words_fit },
            { "a_sign_stays_inside_its_entry", a_sign_stays_inside_its_entry },
            { "every_entry_answers_in_its_whole_part", every_entry_answers_in_its_whole_part },
            { "the_chosen_word_in_a_rail_keeps_its_weight", the_chosen_word_in_a_rail_keeps_its_weight },
            { "the_ground_of_an_entry_ends_above_the_word", the_ground_of_an_entry_ends_above_the_word })
