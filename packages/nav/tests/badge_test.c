#include "ctest/ctest.h"
#include "core/host/host.h"
#include "kit.h"
#include "packages/nav/src/catalog.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    window_width = 360,
    window_height = 640,
    icon_mail = 26,
    icon_home = 21,
    icon_event = 15,
    icon_person = 34,
    error_pill = sdk_box_button_primary | sdk_variant_error << sdk_variant_shift,
    warning_style = sdk_style_badge | sdk_tone_warning << sdk_text_tone_shift,
    error_style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift,
    record_bytes = 128
};

static void set_weight(uint32_t component, double weight) {
    uint8_t bytes[record_bytes];
    RecordsWriter writer;
    records_writer_open(&writer, bytes, sizeof bytes, 99);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = component;
    prop->key = RECORDS_NONE;
    prop->key_name = records_writer_tail(&writer, "weight", 6);
    prop->value = records_value_number;
    prop->number = weight;
    JuiBytes raw = {bytes, records_writer_finish(&writer)};
    kit_refused += jui_engine_apply(&kit_engine, raw) != jui_apply_ok ? 1 : 0;
}

static void check_draw_inside(ctest_t *test, const JuiDraw *draw) {
    CHECK(test, draw != 0);
    if (draw == 0) {
        return;
    }
    CHECK(test, sdk_left(draw->point) + sdk_width(draw->size) <= window_width);
    CHECK(test, sdk_top(draw->point) + sdk_height(draw->size) <= window_height);
}

static void check_pill_badge(ctest_t *test, uint32_t slot, const char *badge) {
    uint32_t node = kit_node_for(slot);
    const JuiDraw *pill = kit_find_rect(node, error_pill);
    const JuiDraw *text = kit_find_text(node, badge);
    check_draw_inside(test, pill);
    check_draw_inside(test, text);
    if (text != 0) {
        CHECK_EQ_U64(test, text->style & sdk_pack_mask, error_style);
    }
    CHECK(test, kit_description_is(node, badge));
}

static void build_four_bar(bool bottom) {
    static const char *const labels[] = {"Mail", "Alerts", "Chat", "News"};
    static const char *const routes[] = {"mail", "alerts", "chat", "news"};
    static const char *const badges[] = {"128", "1204", "3", "new"};
    static const uint32_t icons[] = {icon_mail, icon_event, icon_home, icon_person};
    uint32_t top_kids[] = {1};
    uint32_t bottom_kids[] = {6, 1};
    uint32_t bar_kids[] = {2, 3, 4, 5};
    kit_setup_tree(window_width, window_height);
    kit_add_basic(0, "Column");
    if (bottom) {
        kit_add_text(6, "Body");
        set_weight(6, 1);
    }
    kit_set_children(0, bottom ? bottom_kids : top_kids, bottom ? 2 : 1);
    kit_add_nav(1, nav_nav_bar);
    kit_set_text(1, nav_nav_bar_route, "mail");
    kit_set_children(1, bar_kids, 4);
    for (uint32_t i = 0; i < 4; i++) {
        kit_add_item(i + 2, labels[i], routes[i], icons[i]);
        kit_set_text(i + 2, nav_nav_item_badge, badges[i]);
    }
}

static void check_four_bar_at(ctest_t *test, uint32_t scale, bool bottom) {
    static const char *const badges[] = {"128", "1204", "3", "new"};
    build_four_bar(bottom);
    kit_set_text_scale(scale);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    if (bottom) {
        CHECK(test, sdk_top(kit_engine.frame.point[kit_node_for(1)]) > 400);
    }
    for (uint32_t i = 0; i < 4; i++) {
        check_pill_badge(test, i + 2, badges[i]);
    }
}

static void a_single_top_bar_badge_stays_inside_at_large_text(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    uint32_t top_kids[] = {1};
    uint32_t bar_kids[] = {2, 3};
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        CHECK(test, jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
        kit_setup_tree(window_width, window_height);
        kit_add_basic(0, "Column");
        kit_set_children(0, top_kids, 1);
        kit_add_nav(1, nav_nav_bar);
        kit_set_text(1, nav_nav_bar_route, "mail");
        kit_set_children(1, bar_kids, 2);
        kit_add_item(2, "Mail", "mail", icon_mail);
        kit_set_text(2, nav_nav_item_badge, "3");
        kit_add_item(3, "Home", "home", icon_home);
        kit_set_text_scale(200);
        jui_engine_frame(&kit_engine);
        CHECK_EQ_U64(test, kit_refused, 0);
        check_pill_badge(test, 2, "3");
    }
    CHECK(test, jui_host_theme_restore(&saved));
}

static void top_bar_badges_stay_inside_at_every_text_scale(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    check_four_bar_at(test, 100, false);
    check_four_bar_at(test, 150, false);
    check_four_bar_at(test, 200, false);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void bottom_bar_badges_stay_inside_at_large_text(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    check_four_bar_at(test, 200, true);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void top_rail_badge_stays_inside_at_large_text(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    uint32_t root_kids[] = {1};
    uint32_t rail_kids[] = {2, 3};
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    kit_setup_tree(window_width, window_height);
    kit_add_basic(0, "Row");
    kit_set_children(0, root_kids, 1);
    kit_add_nav(1, nav_navigation_rail);
    kit_set_text(1, nav_navigation_rail_route, "mail");
    kit_set_children(1, rail_kids, 2);
    kit_add_item(2, "Mail", "mail", icon_mail);
    kit_set_text(2, nav_nav_item_badge, "3");
    kit_add_item(3, "Home", "home", icon_home);
    kit_set_text_scale(200);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    check_pill_badge(test, 2, "3");
    CHECK(test, jui_host_theme_restore(&saved));
}

static void top_bar_warning_and_iconless_badges_stay_inside(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    uint32_t top_kids[] = {1};
    uint32_t bar_kids[] = {2, 3};
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    kit_setup_tree(window_width, window_height);
    kit_add_basic(0, "Column");
    kit_set_children(0, top_kids, 1);
    kit_add_nav(1, nav_nav_bar);
    kit_set_text(1, nav_nav_bar_route, "warn");
    kit_set_children(1, bar_kids, 2);
    kit_add_item(2, "Warn", "warn", icon_mail);
    kit_set_text(2, nav_nav_item_mark, "warning");
    kit_set_text(2, nav_nav_item_badge, "3");
    kit_add_item(3, "Plain", "plain", 0);
    kit_set_text(3, nav_nav_item_badge, "3");
    kit_set_text_scale(200);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    const JuiDraw *warn = kit_find_text(kit_node_for(2), "3");
    check_draw_inside(test, warn);
    CHECK(test, warn != 0 && (warn->style & sdk_pack_mask) == warning_style);
    CHECK(test, kit_find_rect(kit_node_for(2), error_pill) == 0);
    CHECK(test, kit_description_is(kit_node_for(2), "3, needs you"));
    check_pill_badge(test, 3, "3");
    CHECK(test, jui_host_theme_restore(&saved));
}

CTEST_SUITE("badge",
            { "a_single_top_bar_badge_stays_inside_at_large_text", a_single_top_bar_badge_stays_inside_at_large_text },
            { "top_bar_badges_stay_inside_at_every_text_scale", top_bar_badges_stay_inside_at_every_text_scale },
            { "bottom_bar_badges_stay_inside_at_large_text", bottom_bar_badges_stay_inside_at_large_text },
            { "top_rail_badge_stays_inside_at_large_text", top_rail_badge_stays_inside_at_large_text },
            { "top_bar_warning_and_iconless_badges_stay_inside", top_bar_warning_and_iconless_badges_stay_inside })
