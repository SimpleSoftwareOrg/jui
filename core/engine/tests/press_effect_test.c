#include <stdio.h>

#include "core/frame/identity.h"
#include "core/frame/motion.h"
#include "core/host/host.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme_axes.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_list,
    slot_row_button,
    slot_row_item,
    slot_slider,
    start_time = 1000000,
    wave_duration = 400000,
    ripple_duration = 250000
};

static const uint64_t start_wall = 1766000000000u;

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void setup_buttons_on(JuiEngine *target, uint32_t theme, uint32_t motion) {
    static const uint32_t children[] = {slot_first, slot_second};
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, 320, 200);
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_preferences(target, motion, records_scroll_desktop);
    kit_component(target, slot_first, "first", "Button");
    kit_action(target, slot_first, "first", "/a");
    kit_component(target, slot_second, "second", "Button");
    kit_action(target, slot_second, "second", "/b");
    kit_component(target, slot_root, "root", "Row");
    kit_children(target, slot_root, children, 2);
}

static void setup_buttons(uint32_t theme, uint32_t motion) {
    setup_buttons_on(&engine, theme, motion);
    kit_frame(&engine, start_wall);
    kit_tick(&engine, start_time - 300000);
    jui_engine_frame(&engine);
    kit_tick(&engine, start_time);
    jui_engine_frame(&engine);
}

static void setup_list_button(uint32_t theme) {
    static const uint32_t root[] = {slot_list};
    static const uint32_t item[] = {slot_row_button};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 120);
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_preferences(&engine, records_motion_full, records_scroll_android);
    kit_component(&engine, slot_row_button, "buy", "Button");
    kit_action(&engine, slot_row_button, "buy", "/buy");
    kit_component(&engine, slot_row_item, "row", "Column");
    kit_children(&engine, slot_row_item, item, 1);
    kit_component(&engine, slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 1);
    kit_template(&engine, slot_list, slot_row_item, "/rows");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_data_container(&engine, "/rows", records_value_array);
    char path[32];
    for (uint32_t i = 0; i < 20; i++) {
        (void)snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_text(&engine, path, "row");
    }
    kit_frame(&engine, start_wall);
    kit_tick(&engine, start_time - 300000);
    jui_engine_frame(&engine);
    kit_tick(&engine, start_time);
    jui_engine_frame(&engine);
}

static void advance(uint64_t time) {
    kit_tick(&engine, time);
    jui_engine_frame(&engine);
}

static SdkPoint centre_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    JuiRect rect = {engine.frame.point[node], engine.frame.size[node]};
    return sdk_point(sdk_left(rect.point) + sdk_width(rect.size) / 2, sdk_top(rect.point) + sdk_height(rect.size) / 2);
}

static void ant_ring_starts_on_release_and_rests(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_ANT, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + 60000});
    advance(start_time + 120000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_wave);
    CHECK(test, engine.frame.ways.effect.progress > 0 && engine.frame.ways.effect.alpha < jui_motion_full);
    CHECK(test, engine.frame.ways.moving);
    advance(start_time + 60000 + wave_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static void replaced_press_switches_to_new_button(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    SdkPoint first = centre_of(slot_first);
    SdkPoint second = centre_of(slot_second);
    kit_click_at(&engine, (KitPlace){sdk_left(first), sdk_top(first), start_time});
    advance(start_time + 60000);
    uint32_t first_draw = engine.frame.ways.effect.draw;
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(second), sdk_top(second), start_time + 60000});
    advance(start_time + 76000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK(test, engine.frame.ways.effect.draw != first_draw);
    CHECK_EQ_U64(test, engine.effect.place.row, jui_component_row(&engine.tables, slot_second));
}

static void let_go_outside_ant_makes_no_ring(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_ANT, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 16000);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){300, 180, start_time + 32000});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){300, 180, start_time + 48000});
    advance(start_time + 100000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
}

static void let_go_outside_material_fades_ripple(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 16000);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){300, 180, start_time + 32000});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){300, 180, start_time + 48000});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK(test, engine.frame.ways.effect.alpha < jui_motion_full);
    advance(start_time + 16000 + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
}

static void scroll_cancels_ring_and_fades_ripple(ctest_t *test) {
    setup_list_button(JUI_THEME_ID_ANT);
    SdkPoint spot = centre_of(slot_row_button);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 16000);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){sdk_left(spot), sdk_top(spot) - 16, start_time + 32000});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot) - 16, start_time + 48000});
    advance(start_time + 100000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    setup_list_button(JUI_THEME_ID_MATERIAL);
    spot = centre_of(slot_row_button);
    CHECK(test, engine.frame.target_count > 0 && sdk_top(spot) > 0);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    CHECK(test, engine.press.armed && !engine.meant.unseen && engine.effect.flags != 0);
    advance(start_time + 16000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){sdk_left(spot), sdk_top(spot) - 16, start_time + 32000});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK(test, engine.frame.ways.effect.alpha < jui_motion_full);
    advance(start_time + 16000 + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
}

static void reduced_motion_shows_no_effect(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_ANT, records_motion_reduced);
    SdkPoint spot = centre_of(slot_first);
    kit_click_at(&engine, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_reduced);
    spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
}

static void material_fast_tap_finishes_whole_ripple(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + 16000});
    advance(start_time + 125000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.alpha, jui_motion_full);
    CHECK(test, engine.frame.ways.effect.progress < jui_motion_full);
    advance(start_time + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.progress, jui_motion_full);
    CHECK_EQ_U64(test, engine.frame.ways.effect.alpha, jui_motion_full);
    advance(start_time + ripple_duration + 125000);
    CHECK(test, engine.frame.ways.effect.alpha > 0 && engine.frame.ways.effect.alpha < jui_motion_full);
    advance(start_time + ripple_duration + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
}

static void keyboard_and_a11y_start_from_the_middle(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    kit_key_at(&engine, records_key_named_base + records_named_tab, false, start_time);
    advance(start_time);
    kit_key_at(&engine, records_key_named_base + records_named_enter, false, start_time);
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.point, UINT32_MAX);
    kit_key_at(&engine, ' ', false, start_time + 60000);
    advance(start_time + 120000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.point, UINT32_MAX);
    kit_a11y(&engine, jui_frame_identity(&engine.frame, kit_node_of(&engine, slot_second)), records_a11y_activate);
    advance(start_time + 120000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.point, UINT32_MAX);
    CHECK_EQ_U64(test, engine.effect.place.row, jui_component_row(&engine.tables, slot_second));
}

static void restore_twin(ctest_t *test) {
    jui_replay_init(&replay, 1);
    CHECK(test, jui_snapshot_write(&engine, &replay));
    uint32_t length = jui_replay_export(&replay, log_bytes, sizeof log_bytes);
    uint32_t offset = 0;
    static JuiSnapshotState state;
    CHECK_EQ_U64(test, jui_snapshot_find((JuiBytes){log_bytes, length}, &offset, &state), jui_snapshot_ok);
    setup_buttons_on(&twin, JUI_THEME_ID_ANT, records_motion_full);
    uint32_t position = offset;
    JuiReplayEntry entry;
    while (jui_replay_next((JuiBytes){log_bytes, length}, &position, &entry)) {
        CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_ok);
        if (entry.kind == jui_replay_state) {
            break;
        }
    }
}

static void snapshot_preserves_effect_in_the_middle(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_ANT, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_click_at(&engine, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 125000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_wave);
    restore_twin(test);
    kit_tick(&engine, start_time + 200000);
    kit_tick(&twin, start_time + 200000);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.frame.ways.effect.kind, engine.frame.ways.effect.kind);
    CHECK_EQ_U64(test, twin.frame.ways.effect.progress, engine.frame.ways.effect.progress);
    CHECK_EQ_U64(test, twin.frame.ways.effect.alpha, engine.frame.ways.effect.alpha);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void material_hold_rests_after_growing(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 125000);
    CHECK(test, engine.frame.ways.moving);
    advance(start_time + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.progress, jui_motion_full);
    CHECK(test, !engine.frame.ways.moving);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static void finger_ripple_keeps_down_time_on_lift(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 125000);
    uint32_t mid = engine.frame.ways.effect.progress;
    CHECK(test, mid > 0 && mid < jui_motion_full);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + 125000});
    advance(start_time + 125000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.progress, mid);
}

CTEST_SUITE("press_effect",
            {"ant_ring_starts_on_release_and_rests", ant_ring_starts_on_release_and_rests},
            {"replaced_press_switches_to_new_button", replaced_press_switches_to_new_button},
            {"let_go_outside_ant_makes_no_ring", let_go_outside_ant_makes_no_ring},
            {"let_go_outside_material_fades_ripple", let_go_outside_material_fades_ripple},
            {"scroll_cancels_ring_and_fades_ripple", scroll_cancels_ring_and_fades_ripple},
            {"reduced_motion_shows_no_effect", reduced_motion_shows_no_effect},
            {"material_fast_tap_finishes_whole_ripple", material_fast_tap_finishes_whole_ripple},
            {"keyboard_and_a11y_start_from_the_middle", keyboard_and_a11y_start_from_the_middle},
            {"snapshot_preserves_effect_in_the_middle", snapshot_preserves_effect_in_the_middle},
            {"material_hold_rests_after_growing", material_hold_rests_after_growing},
            {"finger_ripple_keeps_down_time_on_lift", finger_ripple_keeps_down_time_on_lift})
