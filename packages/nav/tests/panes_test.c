#include "ctest/ctest.h"
#include "core/host/host.h"
#include "kit.h"

#include <string.h>

#include "packages/nav/nav.h"
#include "packages/nav/src/catalog.h"
#include "records/records.h"

enum {
    root_slot,
    part_slot,
    side_slot,
    list_slot,
    detail_slot,
    empty_slot,
    button_slot,
    label_slot,
    host_slot
};

static void press_escape(void) {
    kit_press_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&kit_engine);
}

static bool path_is(const char *path, const char *want) {
    uint32_t found = jui_data_find_raw(&kit_engine.data, 0, (const uint8_t *)path, (uint32_t)strlen(path));
    JuiBytes text = jui_data_text(&kit_engine.data, found);
    return text.length == strlen(want) && (text.length == 0 || memcmp(text.bytes, want, text.length) == 0);
}

static void fill(uint32_t count) {
    uint32_t kids[3] = {list_slot, detail_slot, empty_slot};
    static const char *const words[3] = {"List", "Detail", "Empty"};
    for (uint32_t i = 0; i < count; i++) {
        kit_add_text(kids[i], words[i]);
    }
    kit_set_children(part_slot, kids, count);
}

static void build(uint32_t count, uint32_t width, uint32_t height, bool aside) {
    uint32_t root_kids[2] = {side_slot, part_slot};
    kit_setup_tree(width, height);
    kit_add_basic(root_slot, aside ? "Row" : "Column");
    if (aside) {
        kit_add_text(side_slot, "Navigation sidebar menu");
    }
    kit_add_nav(part_slot, nav_list_detail);
    kit_set_bound(part_slot, nav_list_detail_chosen, "/chosen");
    kit_set_children(root_slot, aside ? root_kids : root_kids + 1, aside ? 2 : 1);
    fill(count);
}

static uint32_t divider_width(uint32_t left) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_divider && sdk_left(draw->point) == left) {
            return sdk_width(draw->size);
        }
    }
    return 0;
}

static const JuiDraw *divider_draw(void) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_divider) {
            return draw;
        }
    }
    return 0;
}

static void list_and_detail_side_by_side_from_900(ctest_t *test) {
    build(2, 900, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    uint32_t detail = kit_node_for(detail_slot);
    uint32_t air = jui_host_token(sdk_token_card_padding);
    uint32_t border = divider_width(384);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, list) && !jui_frame_hidden(&kit_engine.frame, detail));
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[list]), 0);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]), 384 - air);
    CHECK(test, border > 0);
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[detail]), 384 + border + air);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[detail]), 900 - 384 - border - air);
    CHECK(test, kit_unnamed_group(kit_node_for(part_slot)));
}

static void wide_panes_fill_the_part_across_the_line(ctest_t *test) {
    build(2, 1200, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    uint32_t detail = kit_node_for(detail_slot);
    uint32_t air = jui_host_token(sdk_token_card_padding);
    uint32_t line = divider_width(384);
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[list]), 0);
    CHECK(test, line > 0);
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[detail]), 384 + line + air);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]) + air + line + air + sdk_width(kit_engine.frame.size[detail]), 1200);
}

static void no_air_under_900_and_air_from_900(ctest_t *test) {
    uint32_t air = jui_host_token(sdk_token_card_padding);
    build(2, 899, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t detail = kit_node_for(detail_slot);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[detail]), 0);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[detail]), 899);
    CHECK_EQ_U64(test, divider_width(384), 0);
    build(2, 900, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    detail = kit_node_for(detail_slot);
    uint32_t line = divider_width(384);
    CHECK(test, air > 0 && line > 0);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]), 384 - air);
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[detail]), 384 + line + air);
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[detail]), 900 - 384 - line - air);
}

static void check_part_clip(ctest_t *test, uint32_t left, uint32_t width) {
    uint32_t part = kit_node_for(part_slot);
    uint32_t clip = kit_engine.frame.inner[part] & ~(uint32_t)jui_clip_layer;
    CHECK(test, clip > 0 && clip <= kit_engine.frame.clip_count);
    if (clip > 0) {
        const JuiRect *rect = &kit_engine.frame.clips[clip - 1];
        CHECK_EQ_U64(test, sdk_left(rect->point), left);
        CHECK_EQ_U64(test, sdk_width(rect->size), width);
    }
}

static void build_inset(void) {
    uint32_t root_kids[1] = {part_slot};
    uint32_t kids[2] = {list_slot, detail_slot};
    kit_setup_tree(1200, 600);
    kit_add_basic(root_slot, "Card");
    kit_add_nav(part_slot, nav_list_detail);
    kit_set_bound(part_slot, nav_list_detail_chosen, "/chosen");
    kit_add_text(list_slot, "List");
    kit_add_text(detail_slot, "Detail");
    kit_set_children(root_slot, root_kids, 1);
    kit_set_children(part_slot, kids, 2);
}

static void wide_panes_clip_reaches_a_gap_beside_the_part(ctest_t *test) {
    uint32_t gap = jui_host_token(sdk_token_gap);
    build(2, 1200, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    check_part_clip(test, 0, 1200 + gap);
    build_inset();
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t part = kit_node_for(part_slot);
    uint32_t left = sdk_left(kit_engine.frame.point[part]);
    uint32_t width = sdk_width(kit_engine.frame.size[part]);
    CHECK(test, left > gap);
    check_part_clip(test, left - gap, width + gap + gap);
    build(2, 899, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    check_part_clip(test, 0, 899);
}

static void one_pane_under_900(ctest_t *test) {
    build(3, 899, 600, false);
    kit_put_data("/chosen", "");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    uint32_t detail = kit_node_for(detail_slot);
    uint32_t empty = kit_node_for(empty_slot);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, list) && sdk_width(kit_engine.frame.size[list]) == 899);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, detail) && jui_frame_hidden(&kit_engine.frame, empty));
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, list) && jui_frame_hidden(&kit_engine.frame, empty));
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, detail) && sdk_width(kit_engine.frame.size[detail]) == 899);
}

static void its_own_width_counts_and_not_the_windows(ctest_t *test) {
    build(3, 940, 600, true);
    kit_put_data("/chosen", "");
    jui_engine_frame(&kit_engine);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(empty_slot)));
}

static void without_a_width_there_is_one_pane(ctest_t *test) {
    uint32_t part = part_slot;
    build(3, 1200, 600, false);
    kit_add_basic(root_slot, "List");
    kit_set_named_text(root_slot, "direction", "horizontal");
    kit_set_children(root_slot, &part, 1);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK(test, !kit_has_a11y(kit_node_for(list_slot)));
    CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[kit_node_for(detail_slot)]), 0);
}

static void the_chosen_word_decides_the_pane(ctest_t *test) {
    build(2, 600, 500, false);
    kit_put_data("/chosen", "");
    jui_engine_frame(&kit_engine);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    kit_put_data("/chosen", "alpha");
    jui_engine_frame(&kit_engine);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    kit_set_viewport(1000, 500);
    jui_engine_frame(&kit_engine);
    CHECK(test, path_is("/chosen", "alpha"));
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    kit_set_viewport(600, 500);
    jui_engine_frame(&kit_engine);
    CHECK(test, path_is("/chosen", "alpha"));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
}

static void check_empty_geometry(ctest_t *test, uint32_t list, uint32_t empty, uint32_t air) {
    const JuiDraw *line = divider_draw();
    CHECK(test, line != 0);
    if (line != 0) {
        uint32_t left = sdk_left(line->point);
        uint32_t border = sdk_width(line->size);
        CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[empty]), left + border + air);
        CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]), left - air);
        CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]) + air + border + air + sdk_width(kit_engine.frame.size[empty]), 1000);
    }
}

static void nothing_chosen_shows_the_third_child(ctest_t *test) {
    uint32_t air = jui_host_token(sdk_token_card_padding);
    build(3, 1000, 600, false);
    kit_put_data("/chosen", "");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    uint32_t empty = kit_node_for(empty_slot);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, list));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, empty));
    check_empty_geometry(test, list, empty, air);
    kit_put_data("/chosen", "row2");
    jui_engine_frame(&kit_engine);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, empty));
}

static void nothing_chosen_without_a_third_child_shows_the_list_alone(ctest_t *test) {
    uint32_t air = jui_host_token(sdk_token_card_padding);
    build(2, 1000, 600, false);
    kit_put_data("/chosen", "");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, list));
    CHECK(test, jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    const JuiDraw *line = divider_draw();
    CHECK(test, line != 0);
    if (line != 0) {
        CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[list]), sdk_left(line->point) - air);
    }
}

static uint32_t measured_line(double wanted) {
    build(2, 1200, 600, false);
    if (wanted != 0) {
        kit_set_num(part_slot, nav_list_detail_list_width, wanted);
    }
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    return sdk_width(kit_engine.frame.size[kit_node_for(list_slot)]) + jui_host_token(sdk_token_card_padding);
}

static void list_width_is_held_between_its_limits(ctest_t *test) {
    CHECK_EQ_U64(test, measured_line(0), 384);
    CHECK_EQ_U64(test, measured_line(100), 240);
    CHECK_EQ_U64(test, measured_line(-50), 240);
    CHECK_EQ_U64(test, measured_line(420), 420);
    CHECK_EQ_U64(test, measured_line(900), 560);
}

static void a_hidden_pane_is_not_laid_out(ctest_t *test) {
    build(3, 600, 500, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t list = kit_node_for(list_slot);
    uint32_t empty = kit_node_for(empty_slot);
    CHECK(test, jui_frame_hidden(&kit_engine.frame, list) && kit_engine.frame.size[list] == 0);
    CHECK(test, (kit_engine.frame.unmounted[list / jui_frame_hidden_bits] >> (list % jui_frame_hidden_bits) & 1) != 0);
    CHECK(test, !kit_has_a11y(list) && !kit_has_a11y(empty));
}

static void build_detail_button(void) {
    uint32_t detail_kid = button_slot;
    uint32_t label_kid = label_slot;
    kit_add_basic(detail_slot, "Column");
    kit_add_basic(button_slot, "Button");
    kit_add_text(label_slot, "Close");
    kit_set_children(detail_slot, &detail_kid, 1);
    kit_set_child(button_slot, &label_kid);
}

static void build_in_host(bool bound) {
    uint32_t root_kid = host_slot;
    uint32_t host_kids[2] = {empty_slot, part_slot};
    uint32_t kids[2] = {list_slot, detail_slot};
    kit_setup_tree(600, 500);
    kit_add_basic(root_slot, "Column");
    kit_add_nav(host_slot, nav_nav_host);
    kit_set_bound(host_slot, nav_nav_host_route, "/nav/route");
    kit_set_bound(host_slot, nav_nav_host_routes, "/routes");
    kit_add_text(empty_slot, "Home");
    kit_add_nav(part_slot, nav_list_detail);
    if (bound) {
        kit_set_bound(part_slot, nav_list_detail_chosen, "/chosen");
    } else {
        kit_set_text(part_slot, nav_list_detail_chosen, "row1");
    }
    kit_add_text(list_slot, "List");
    build_detail_button();
    kit_set_children(root_slot, &root_kid, 1);
    kit_set_children(host_slot, host_kids, 2);
    kit_set_children(part_slot, kids, 2);
}

static void open_inbox(bool bound) {
    build_in_host(bound);
    kit_put_array("/routes");
    kit_put_data("/routes/0", "home");
    kit_put_data("/routes/1", "inbox");
    kit_put_array("/nav/stack");
    kit_put_data("/nav/stack/0", "home");
    kit_put_data("/nav/route", "inbox");
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    kit_press_key(records_key_named_base + records_named_tab);
}

static void escape_closes_the_detail_before_the_page(ctest_t *test) {
    open_inbox(true);
    press_escape();
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, path_is("/chosen", "") && path_is("/nav/route", "inbox"));
    press_escape();
    CHECK(test, path_is("/nav/route", "home"));
}

static void a_plain_chosen_word_leaves_escape_to_the_page(ctest_t *test) {
    open_inbox(false);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(detail_slot)));
    press_escape();
    CHECK(test, path_is("/nav/route", "home"));
}

static void escape_closes_the_detail_only_when_narrow(ctest_t *test) {
    build(2, 1000, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    press_escape();
    CHECK(test, path_is("/chosen", "row1"));
    kit_set_viewport(600, 600);
    jui_engine_frame(&kit_engine);
    press_escape();
    CHECK(test, path_is("/chosen", ""));
}

static void check_half(ctest_t *test, uint32_t width) {
    build(2, width, 600, false);
    kit_set_text_scale(200);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    uint32_t list = sdk_width(kit_engine.frame.size[kit_node_for(list_slot)]);
    uint32_t detail = sdk_width(kit_engine.frame.size[kit_node_for(detail_slot)]);
    uint32_t air = jui_host_token(sdk_token_card_padding);
    uint32_t border = jui_host_token(sdk_token_border_width);
    kit_set_text_scale(100);
    CHECK(test, list > 384 && list + air <= width / 2 && detail + air >= width / 2 - 1);
    CHECK_EQ_U64(test, list + air + border + air + detail, width);
}

static void two_hundred_percent_text_leaves_half_to_the_detail(ctest_t *test) {
    check_half(test, 900);
    check_half(test, 1200);
}

static void list_width_limits_do_not_underflow_at_two_hundred_percent(ctest_t *test) {
    uint32_t air = jui_host_token(sdk_token_card_padding);
    uint32_t widths[2] = {240, 560};
    for (uint32_t i = 0; i < 2; i++) {
        build(2, 1200, 600, false);
        kit_set_num(part_slot, nav_list_detail_list_width, widths[i]);
        kit_set_text_scale(200);
        kit_put_data("/chosen", "row1");
        jui_engine_frame(&kit_engine);
        kit_set_text_scale(100);
        uint32_t list = kit_node_for(list_slot);
        uint32_t detail = kit_node_for(detail_slot);
        const JuiDraw *line = divider_draw();
        CHECK(test, line != 0);
        if (line == 0) {
            continue;
        }
        uint32_t left = sdk_left(line->point);
        uint32_t border = sdk_width(line->size);
        uint32_t list_width = sdk_width(kit_engine.frame.size[list]);
        uint32_t detail_width = sdk_width(kit_engine.frame.size[detail]);
        CHECK(test, left > air && list_width > 0 && list_width <= 1200);
        CHECK(test, detail_width > 0 && detail_width <= 1200);
        CHECK_EQ_U64(test, sdk_left(kit_engine.frame.point[detail]), left + border + air);
        CHECK_EQ_U64(test, list_width + air + border + air + detail_width, 1200);
    }
}

static void one_child_or_none_does_not_break(ctest_t *test) {
    build(0, 1000, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, sdk_height(kit_engine.frame.size[kit_node_for(part_slot)]), 0);
    build(1, 600, 600, false);
    kit_put_data("/chosen", "row1");
    jui_engine_frame(&kit_engine);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    kit_set_viewport(1000, 600);
    jui_engine_frame(&kit_engine);
    CHECK(test, !jui_frame_hidden(&kit_engine.frame, kit_node_for(list_slot)));
    CHECK_EQ_U64(test, sdk_width(kit_engine.frame.size[kit_node_for(list_slot)]), 384);
    CHECK_EQ_U64(test, divider_width(384), 0);
    CHECK(test, divider_draw() == 0);
}

static void check_marked(ctest_t *test, uint32_t open, uint32_t shut) {
    CHECK(test, kit_find_rect(open, sdk_box_mark) != 0 && kit_find_rect(shut, sdk_box_button_borderless) != 0);
    CHECK(test, kit_has_a11y_flag(open, sdk_a11y_current) && !kit_has_a11y_flag(shut, sdk_a11y_current));
}
static void only_the_open_row_is_marked(ctest_t *test) {
    kit_panes_rows_scene(1280); kit_put_data("/chosen", "b"); jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    check_marked(test, kit_panes_row(1), kit_panes_row(0));
    CHECK(test, kit_find_rect(kit_panes_row(2), sdk_box_button_borderless) != 0);
    kit_put_data("/chosen", "c"); jui_engine_frame(&kit_engine);
    check_marked(test, kit_panes_row(2), kit_panes_row(1));
}
static void a_narrow_part_marks_nothing_and_does_not_open(ctest_t *test) {
    kit_panes_rows_scene(600); kit_put_data("/chosen", "b"); jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_engine.frame.open_node, jui_row_none);
    CHECK_EQ_U64(test, kit_engine.frame.open_slot, jui_row_none);
    CHECK(test, !kit_any_box(sdk_box_mark));
    kit_set_viewport(1280, 600); jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_engine.frame.open_node, kit_node_for(part_slot));
    CHECK(test, kit_find_rect(kit_panes_row(1), sdk_box_mark) != 0);
}
static void a_detail_row_with_the_same_id_is_marked_too(ctest_t *test) {
    kit_panes_rows_scene(1280);
    kit_put_array("/notes"); kit_put_data("/notes/0/id", "b"); kit_put_data("/notes/0/name", "Same id");
    kit_put_data("/chosen", "b"); jui_engine_frame(&kit_engine);
    CHECK(test, kit_find_rect(kit_panes_row(1), sdk_box_mark) != 0 && kit_find_rect(kit_panes_detail_row(0), sdk_box_mark) != 0);
    CHECK(test, kit_has_a11y_flag(kit_panes_row(1), sdk_a11y_current) && kit_has_a11y_flag(kit_panes_detail_row(0), sdk_a11y_current));
}

CTEST_SUITE("panes",
            { "list_and_detail_side_by_side_from_900", list_and_detail_side_by_side_from_900 },
            { "wide_panes_fill_the_part_across_the_line", wide_panes_fill_the_part_across_the_line },
            { "wide_panes_clip_reaches_a_gap_beside_the_part", wide_panes_clip_reaches_a_gap_beside_the_part },
            { "no_air_under_900_and_air_from_900", no_air_under_900_and_air_from_900 },
            { "one_pane_under_900", one_pane_under_900 },
            { "its_own_width_counts_and_not_the_windows", its_own_width_counts_and_not_the_windows },
            { "without_a_width_there_is_one_pane", without_a_width_there_is_one_pane },
            { "the_chosen_word_decides_the_pane", the_chosen_word_decides_the_pane },
            { "nothing_chosen_shows_the_third_child", nothing_chosen_shows_the_third_child },
            { "nothing_chosen_without_a_third_child_shows_the_list_alone", nothing_chosen_without_a_third_child_shows_the_list_alone },
            { "list_width_is_held_between_its_limits", list_width_is_held_between_its_limits },
            { "a_hidden_pane_is_not_laid_out", a_hidden_pane_is_not_laid_out },
            { "escape_closes_the_detail_only_when_narrow", escape_closes_the_detail_only_when_narrow },
            { "escape_closes_the_detail_before_the_page", escape_closes_the_detail_before_the_page },
            { "a_plain_chosen_word_leaves_escape_to_the_page", a_plain_chosen_word_leaves_escape_to_the_page },
            { "two_hundred_percent_text_leaves_half_to_the_detail", two_hundred_percent_text_leaves_half_to_the_detail },
            { "list_width_limits_do_not_underflow_at_two_hundred_percent", list_width_limits_do_not_underflow_at_two_hundred_percent },
            { "one_child_or_none_does_not_break", one_child_or_none_does_not_break },
            { "only_the_open_row_is_marked", only_the_open_row_is_marked },
            { "a_narrow_part_marks_nothing_and_does_not_open", a_narrow_part_marks_nothing_and_does_not_open },
            { "a_detail_row_with_the_same_id_is_marked_too", a_detail_row_with_the_same_id_is_marked_too })
