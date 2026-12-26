#include "core/frame/motion.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme_axes.h"

enum {
    slot_root,
    slot_field,
    slot_button,
    start_time = 1000000,
    held_time = 60000,
    step_time = 50000,
    steps = 30
};

static const uint64_t start_wall = 1766000000000u;

static JuiEngine engine;

static void advance(uint64_t time) {
    kit_tick(&engine, time);
    jui_engine_frame(&engine);
}

static void setup(uint32_t theme) {
    static const uint32_t children[] = {slot_field, slot_button};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 320, 200);
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_component(&engine, slot_field, "field", "TextField");
    kit_component(&engine, slot_button, "button", "Button");
    kit_action(&engine, slot_button, "button", "/a");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_frame(&engine, start_wall);
    advance(start_time - 300000);
    advance(start_time);
}

static SdkPoint centre_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    JuiRect rect = {engine.frame.point[node], engine.frame.size[node]};
    return sdk_point(sdk_left(rect.point) + sdk_width(rect.size) / 2, sdk_top(rect.point) + sdk_height(rect.size) / 2);
}

static uint32_t frames_with_effect(uint32_t slot) {
    SdkPoint spot = centre_of(slot);
    uint32_t count = 0;
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + held_time);
    count += engine.frame.ways.effect.kind != jui_way_effect_none ? 1 : 0;
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + held_time});
    for (uint32_t i = 1; i <= steps; i++) {
        advance(start_time + held_time + i * step_time);
        count += engine.frame.ways.effect.kind != jui_way_effect_none ? 1 : 0;
    }
    return count;
}

static void click_on_a_field_starts_no_effect(ctest_t *test) {
    static const uint32_t themes[] = {JUI_THEME_ID_ANT, JUI_THEME_ID_MATERIAL};
    for (uint32_t i = 0; i < 2; i++) {
        setup(themes[i]);
        CHECK_EQ_U64(test, frames_with_effect(slot_field), 0);
        CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_field)]);
        CHECK(test, !engine.frame.ways.moving);
        setup(themes[i]);
        CHECK(test, frames_with_effect(slot_button) > 0);
    }
}

CTEST_SUITE("press_effect_field", {"click_on_a_field_starts_no_effect", click_on_a_field_starts_no_effect})
