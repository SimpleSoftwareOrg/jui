#include <stdio.h>

#include "core/frame/identity.h"
#include "core/frame/motion.h"
#include "core/host/host.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "render/paint/paint.h"
#include "render/raster/raster.h"
#include "theme/theme_axes.h"

enum {
    slot_root,
    slot_first,
    slot_label,
    slot_second,
    slot_other,
    slot_list,
    slot_row_button,
    slot_row_item,
    slot_slider,
    start_time = 1000000,
    wave_spread_us = 400000,
    wave_calm_us = 65536,
    wave_end_us = 1500000,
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

static void check_wave_at(ctest_t *test, uint64_t time, uint32_t progress, uint32_t alpha) {
    advance(time);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_wave);
    CHECK_EQ_U64(test, engine.frame.ways.effect.progress, progress);
    CHECK_EQ_U64(test, engine.frame.ways.effect.alpha, alpha);
    uint64_t next = jui_engine_wake_at(&engine) - engine.clock;
    CHECK(test, progress < jui_motion_full ? next == 0 : next > 0 && next <= wave_calm_us);
}

static void ant_ring_starts_on_release_and_rests(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_ANT, records_motion_full);
    SdkPoint spot = centre_of(slot_first);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + 60000});
    check_wave_at(test, start_time + 120000, 122, 200);
    check_wave_at(test, start_time + 185000, 179, 172);
    check_wave_at(test, start_time + 60000 + wave_spread_us, jui_motion_full, 103);
    check_wave_at(test, start_time + 60000 + 1400000, jui_motion_full, 13);
    advance(start_time + 60000 + wave_end_us);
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

static void setup_primary_bound(uint32_t theme) {
    static const uint32_t children[] = {slot_first};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 320, 200);
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_data_text(&engine, "/label", "Pay");
    kit_component(&engine, slot_label, "pay_label", "Text");
    kit_bound(&engine, slot_label, "text", "/label");
    kit_component(&engine, slot_first, "pay", "Button");
    kit_text(&engine, slot_first, "variant", "primary");
    kit_child_at(&engine, slot_first, "child", slot_label);
    kit_action(&engine, slot_first, "pay", "/pay");
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, children, 1);
    kit_frame(&engine, start_wall);
    advance(start_time - 300000);
    advance(start_time);
}

static void show_root(const uint32_t *children, uint32_t count) {
    kit_children(&engine, slot_root, children, count);
    jui_engine_frame(&engine);
}

static void quick_tap(uint64_t hold_us, const char *words) {
    SdkPoint spot = centre_of(slot_first);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + hold_us);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + hold_us});
    kit_data_text(&engine, "/label", words);
}

static void material_quick_tap_survives_word_change(ctest_t *test) {
    setup_primary_bound(JUI_THEME_ID_MATERIAL);
    quick_tap(60000, "Paid");
    advance(start_time + 90000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_ripple);
    CHECK_EQ_U64(test, engine.frame.ways.effect.alpha, jui_motion_full);
    CHECK(test, engine.frame.ways.effect.progress > 0 && engine.frame.ways.effect.progress < jui_motion_full);
    advance(start_time + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.progress, jui_motion_full);
    CHECK_EQ_U64(test, engine.frame.ways.effect.alpha, jui_motion_full);
    advance(start_time + ripple_duration + 125000);
    CHECK(test, engine.frame.ways.effect.alpha > 0 && engine.frame.ways.effect.alpha < jui_motion_full);
    advance(start_time + ripple_duration + ripple_duration);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
}

static void ant_quick_tap_survives_word_change(ctest_t *test) {
    setup_primary_bound(JUI_THEME_ID_ANT);
    quick_tap(75000, "Paid");
    check_wave_at(test, start_time + 135000, 122, 200);
    check_wave_at(test, start_time + 75000 + wave_spread_us, jui_motion_full, 103);
    advance(start_time + 75000 + wave_end_us);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
}

static void page_gone_ends_effect_at_once(ctest_t *test) {
    static const uint32_t gone[] = {slot_other};
    static const uint32_t back[] = {slot_first, slot_second};
    setup_buttons(JUI_THEME_ID_ANT, records_motion_full);
    kit_component(&engine, slot_other, "other", "Text");
    SdkPoint spot = centre_of(slot_first);
    kit_click_at(&engine, (KitPlace){sdk_left(spot), sdk_top(spot), start_time});
    advance(start_time + 60000);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_wave);
    show_root(gone, 1);
    CHECK_EQ_U64(test, engine.effect.flags, 0);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    CHECK(test, !engine.frame.ways.moving);
    show_root(back, 2);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
    spot = centre_of(slot_first);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){sdk_left(spot), sdk_top(spot), start_time + 60000});
    CHECK(test, engine.effect.flags != 0);
    show_root(gone, 1);
    CHECK_EQ_U64(test, engine.effect.flags, 0);
}

static uint32_t button_share(void) {
    uint32_t index = engine.frame.ways.effect.draw;
    return index < engine.frame.draw_count ? engine.frame.draws[index].text_length & jui_motion_mask : 0;
}

static uint32_t pay_fill_pixel(uint32_t node) {
    static struct render_instance painted[64];
    static uint8_t pixels[320 * raster_pixel_bytes];
    static struct render_list list;
    const struct render_surface surface = {320, 200, 320, 200};
    uint32_t column = sdk_left(engine.frame.point[node]) + 6;
    uint32_t row = sdk_top(engine.frame.point[node]) + 6;
    render_list_reset(&list, painted, 64, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, paint_scale_unit, {NULL, 0}};
    (void)paint_frame(&target, &engine.frame);
    struct raster_rows band = {pixels, 320, row, 1};
    raster_rows(&list, NULL, &band);
    const uint8_t *pixel = pixels + column * raster_pixel_bytes;
    return (uint32_t)pixel[0] << 16 | (uint32_t)pixel[1] << 8 | pixel[2];
}

static uint32_t colour_gap(uint32_t first, uint32_t second) {
    uint32_t gap = 0;
    for (uint32_t shift = 0; shift <= 16; shift += 8) {
        uint32_t one = (first >> shift) & UINT8_MAX;
        uint32_t other = (second >> shift) & UINT8_MAX;
        gap += one > other ? one - other : other - one;
    }
    return gap;
}

static void check_shares(ctest_t *test, const uint32_t *shares) {
    CHECK(test, shares[0] > 0);
    CHECK(test, shares[0] < shares[1]);
    CHECK(test, shares[1] < shares[2]);
    CHECK(test, shares[2] < jui_motion_full);
    CHECK(test, shares[3] == 0);
    CHECK(test, shares[4] == 0);
}

static void check_colours(ctest_t *test, const uint32_t *alphas, const uint32_t *colours) {
    CHECK_EQ_U64(test, alphas[0], jui_motion_full);
    for (uint32_t i = 0; i < 3; i++) {
        CHECK(test, alphas[i + 1] < alphas[i]);
    }
    CHECK(test, alphas[3] > 0);
    for (uint32_t i = 0; i < 4; i++) {
        CHECK(test, colour_gap(colours[i], colours[4]) > colour_gap(colours[i + 1], colours[4]));
    }
}

static void material_primary_release_leaves_smoothly(ctest_t *test) {
    static const uint32_t times[] = {0, 30000, 60000, 125000, 250000};
    uint32_t shares[5];
    uint32_t alphas[5];
    uint32_t colours[5];
    setup_primary_bound(JUI_THEME_ID_MATERIAL);
    quick_tap(300000, "Pay");
    for (uint32_t i = 0; i < 5; i++) {
        advance(start_time + 300000 + times[i]);
        shares[i] = button_share();
        alphas[i] = engine.frame.ways.effect.alpha;
        colours[i] = pay_fill_pixel(kit_node_of(&engine, slot_first));
    }
    check_shares(test, shares);
    check_colours(test, alphas, colours);
    CHECK_EQ_U64(test, engine.frame.ways.effect.kind, jui_way_effect_none);
}

static void ripple_at_point(SdkPoint point, JuiWayEffect *effect, uint64_t *digest) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(point), sdk_top(point), start_time});
    advance(start_time + 60000);
    *effect = engine.frame.ways.effect;
    *digest = engine.frame.digest;
}

static void digest_tracks_ripple_point(ctest_t *test) {
    setup_buttons(JUI_THEME_ID_MATERIAL, records_motion_full);
    uint32_t node = kit_node_of(&engine, slot_first);
    JuiRect rect = {engine.frame.point[node], engine.frame.size[node]};
    JuiWayEffect left_effect;
    JuiWayEffect right_effect;
    uint64_t left_digest = 0;
    uint64_t right_digest = 0;
    ripple_at_point(sdk_point(sdk_left(rect.point) + 4, sdk_top(rect.point) + 8), &left_effect, &left_digest);
    ripple_at_point(sdk_point(sdk_left(rect.point) + sdk_width(rect.size) - 4, sdk_top(rect.point) + 8), &right_effect, &right_digest);
    CHECK_EQ_U64(test, left_effect.draw, right_effect.draw);
    CHECK_EQ_U64(test, left_effect.kind, right_effect.kind);
    CHECK_EQ_U64(test, left_effect.progress, right_effect.progress);
    CHECK_EQ_U64(test, left_effect.alpha, right_effect.alpha);
    CHECK(test, left_effect.point != right_effect.point);
    CHECK(test, left_digest != right_digest);
}

CTEST_SUITE("press_effect",
            {"ant_ring_starts_on_release_and_rests", ant_ring_starts_on_release_and_rests},
            {"replaced_press_switches_to_new_button", replaced_press_switches_to_new_button},
            {"let_go_outside_ant_makes_no_ring", let_go_outside_ant_makes_no_ring},
            {"let_go_outside_material_fades_ripple", let_go_outside_material_fades_ripple},
            {"scroll_cancels_ring_and_fades_ripple", scroll_cancels_ring_and_fades_ripple},
            {"reduced_motion_shows_no_effect", reduced_motion_shows_no_effect},
            {"material_fast_tap_finishes_whole_ripple", material_fast_tap_finishes_whole_ripple},
            {"material_quick_tap_survives_word_change", material_quick_tap_survives_word_change},
            {"ant_quick_tap_survives_word_change", ant_quick_tap_survives_word_change},
            {"page_gone_ends_effect_at_once", page_gone_ends_effect_at_once},
            {"material_primary_release_leaves_smoothly", material_primary_release_leaves_smoothly},
            {"digest_tracks_ripple_point", digest_tracks_ripple_point},
            {"keyboard_and_a11y_start_from_the_middle", keyboard_and_a11y_start_from_the_middle},
            {"snapshot_preserves_effect_in_the_middle", snapshot_preserves_effect_in_the_middle},
            {"material_hold_rests_after_growing", material_hold_rests_after_growing},
            {"finger_ripple_keeps_down_time_on_lift", finger_ripple_keeps_down_time_on_lift})
