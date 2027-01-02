#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_panel,
    slot_first,
    entries = 6,
    catalog = 1,
    overlay_hash = 0x51a7f,
    entry_height = 60,
    title_height = 40,
    window_width = 400,
    window_low = 200,
    window_high = 600
};

static JuiEngine engine;
static const char *const texts[] = {"/open"};

static bool is_open(SdkNode node) {
    return sdk_number(node, sdk_model(0)) != 0;
}

static void panel_constrain(SdkNode node, SdkSize max) {
    if (is_open(node) && max != 0) {
        sdk_overlay(node, sdk_overlay_modal);
        return;
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_hide(sdk_child(node, i));
    }
}

static SdkSize panel_measure(SdkNode node, SdkSize max) {
    uint32_t height = title_height + entries * entry_height;
    return is_open(node) ? sdk_size(sdk_width(max), height < sdk_height(max) ? height : sdk_height(max)) : 0;
}

static void panel_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!is_open(node)) {
        return;
    }
    SdkPoint content = point + sdk_point(0, title_height);
    sdk_overlay_box(node, point, size, sdk_box_card);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_place(sdk_child(node, i), content + sdk_point(0, i * entry_height), sdk_size(sdk_width(size), entry_height));
    }
    sdk_scroll(node, content, size - sdk_size(0, title_height), sdk_axis_vertical);
}

static const SdkComponent components[] = {{panel_constrain, panel_measure, panel_paint, 0, sdk_value_lifted}};
static const SdkPackage panels = {
    .abi_hash = sdk_abi_hash, .catalog_hash = overlay_hash, .component_count = 1, .components = components, .text_count = 1, .texts = texts};

static void show(uint32_t open) {
    kit_data_flag(&engine, "/open", open);
    jui_engine_frame(&engine);
}

static void screen(const char *root) {
    static const uint32_t panel[] = {slot_panel};
    uint32_t children[entries];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, window_low);
    kit_catalog(&engine, catalog, "https://example.org/panels.json", overlay_hash);
    kit_component(&engine, slot_root, "root", root);
    kit_children(&engine, slot_root, panel, 1);
    kit_typed(&engine, slot_panel, catalog, 0);
    for (uint32_t i = 0; i < entries; i++) {
        static const char *const names[entries] = {"one", "two", "three", "four", "five", "six"};
        children[i] = slot_first + i;
        kit_component(&engine, children[i], names[i], "Button");
        kit_action(&engine, children[i], names[i], "/open");
    }
    kit_children(&engine, slot_panel, children, entries);
    (void)jui_engine_register(&engine, &panels);
    show(1);
}

static const JuiScroll *panel_scroll(void) {
    return jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot_panel));
}

static uint32_t offset_now(void) {
    const JuiScroll *scroll = panel_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void wheel(void) {
    kit_scroll(&engine, window_width / 2, window_low - 1, INT16_MAX);
    jui_engine_frame(&engine);
}

static void the_content_is_measured_from_the_scroll_area(ctest_t *test) {
    screen("Column");
    const JuiScroll *scroll = panel_scroll();
    CHECK(test, scroll != 0);
    CHECK_EQ_U64(test, scroll != 0 ? scroll->content : 0, entries * entry_height);
    wheel();
    CHECK_EQ_U64(test, offset_now(), entries * entry_height + title_height - window_low);
}

static void opened_anew_it_starts_at_the_top(ctest_t *test) {
    screen("Column");
    wheel();
    CHECK(test, offset_now() > 0);
    show(0);
    CHECK(test, panel_scroll() == 0);
    show(1);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void a_window_that_grows_and_shrinks_keeps_no_old_place(ctest_t *test) {
    screen("Column");
    wheel();
    kit_viewport(&engine, window_width, window_high);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset_now(), 0);
    CHECK_EQ_U64(test, jui_engine_target_at(&engine, sdk_point(window_width / 2, title_height + 1)) != jui_row_none, 1);
    kit_viewport(&engine, window_width, window_low);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void a_parent_that_cuts_it_off_does_not_place_it(ctest_t *test) {
    screen("Card");
    uint32_t node = kit_node_of(&engine, slot_panel);
    CHECK_EQ_U64(test, engine.frame.point[node], 0);
    CHECK_EQ_U64(test, engine.frame.size[node], sdk_size(window_width, window_low));
}

CTEST_SUITE("overlay_high",
            { "the_content_is_measured_from_the_scroll_area", the_content_is_measured_from_the_scroll_area },
            { "opened_anew_it_starts_at_the_top", opened_anew_it_starts_at_the_top },
            { "a_window_that_grows_and_shrinks_keeps_no_old_place", a_window_that_grows_and_shrinks_keeps_no_old_place },
            { "a_parent_that_cuts_it_off_does_not_place_it", a_parent_that_cuts_it_off_does_not_place_it })
