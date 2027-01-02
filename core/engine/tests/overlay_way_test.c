#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_low,
    slot_low_button,
    slot_high,
    slot_high_button,
    catalog = 1,
    way_hash = 0x3a11,
    panel_side = 100,
    step_us = 16384,
    most_steps = 24,
    begun = 1000000
};

enum {
    kind_low,
    kind_high
};

static JuiEngine engine;
static uint64_t now;

static const char *const texts[] = {"/low", "/high"};

static bool open_of(SdkNode node, uint32_t text) {
    return sdk_number(node, sdk_model(text)) != 0;
}

static void constrain(SdkNode node, SdkSize max, uint32_t text) {
    if (open_of(node, text) && max != 0) {
        sdk_overlay(node, sdk_overlay_modal);
        sdk_focus_scope(node, 1);
    } else {
        sdk_hide(sdk_child(node, 0));
    }
}

static void low_constrain(SdkNode node, SdkSize max) {
    constrain(node, max, kind_low);
}

static void high_constrain(SdkNode node, SdkSize max) {
    constrain(node, max, kind_high);
}

static SdkSize low_measure(SdkNode node, SdkSize max) {
    return max != 0 && open_of(node, kind_low) ? sdk_size(panel_side, panel_side) : 0;
}

static SdkSize high_measure(SdkNode node, SdkSize max) {
    return max != 0 && open_of(node, kind_high) ? sdk_size(panel_side, panel_side) : 0;
}

static void panel_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    sdk_rect(point, sdk_size(panel_side, panel_side), sdk_box_card);
    sdk_place(sdk_child(node, 0), point, sdk_child_size(sdk_child(node, 0)));
    sdk_a11y(node, sdk_role_dialog, sdk_slot_count);
}

static const SdkComponent components[] = {
    [kind_low] = {low_constrain, low_measure, panel_paint, 0, 0},
    [kind_high] = {high_constrain, high_measure, panel_paint, 0, 0},
};

static const SdkPackage dialogs = {.abi_hash = sdk_abi_hash, .catalog_hash = way_hash, .component_count = 2, .components = components,
                                   .text_count = 2, .texts = texts};

static void dialog(uint32_t slot, uint32_t kind, uint32_t child, const char *name) {
    kit_typed(&engine, slot, catalog, kind);
    kit_children(&engine, slot, &child, 1);
    kit_component(&engine, child, name, "Button");
    kit_action(&engine, child, name, "/note");
}

static void screen(uint32_t motion) {
    static const uint32_t root[] = {slot_low, slot_high};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 400);
    kit_preferences(&engine, motion, records_scroll_desktop);
    kit_catalog(&engine, catalog, "https://example.org/ways.json", way_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 2);
    dialog(slot_low, kind_low, slot_low_button, "low");
    dialog(slot_high, kind_high, slot_high_button, "high");
    (void)jui_engine_register(&engine, &dialogs);
    now = begun;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
}

static void open_dialog(const char *path) {
    kit_data_flag(&engine, path, 1);
    jui_engine_frame(&engine);
}

static void step(uint32_t count) {
    now += (uint64_t)count * step_us;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
}

static uint32_t share_of(uint32_t kind, uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].kind == kind && frame->draws[i].node == kit_node_of(&engine, slot)) {
            return frame->draws[i].style;
        }
    }
    return UINT32_MAX;
}

static uint32_t scrim_missing(uint32_t slot) {
    uint32_t missing = share_of(jui_draw_scrim, slot);
    return missing == UINT32_MAX ? (uint32_t)jui_motion_full : missing;
}

static bool reached(uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = frame->modal_first; i < frame->target_count; i++) {
        if (frame->targets[i].node == kit_node_of(&engine, slot)) {
            return true;
        }
    }
    return false;
}

static void a_dialog_comes_step_by_step_and_then_rests(ctest_t *test) {
    screen(records_motion_full);
    open_dialog("/low");
    uint32_t share = share_of(jui_draw_way, slot_low);
    uint32_t steps = 0;
    CHECK(test, share > 0 && share < jui_motion_full);
    CHECK(test, reached(slot_low_button));
    while (engine.frame.ways.moving && steps < most_steps) {
        step(1);
        CHECK(test, share_of(jui_draw_way, slot_low) >= share);
        CHECK_EQ_U64(test, scrim_missing(slot_low) + share_of(jui_draw_way, slot_low), jui_motion_full);
        share = share_of(jui_draw_way, slot_low);
        steps++;
    }
    CHECK(test, steps > 3 && steps < most_steps);
    CHECK_EQ_U64(test, share, jui_motion_full);
}

static void a_dialog_that_stands_never_comes_again(ctest_t *test) {
    screen(records_motion_full);
    open_dialog("/low");
    step(most_steps);
    now += (1ULL << 32) - (uint64_t)most_steps * step_us;
    step(0);
    CHECK_EQ_U64(test, share_of(jui_draw_way, slot_low), jui_motion_full);
    CHECK(test, !engine.frame.ways.moving);
}

static void a_dialog_stands_at_once_with_reduced_motion(ctest_t *test) {
    screen(records_motion_reduced);
    open_dialog("/low");
    CHECK_EQ_U64(test, share_of(jui_draw_way, slot_low), jui_motion_full);
    CHECK_EQ_U64(test, share_of(jui_draw_scrim, slot_low), 0);
    CHECK(test, !engine.frame.ways.moving);
}

static void one_scrim_takes_over_from_the_other(ctest_t *test) {
    screen(records_motion_full);
    open_dialog("/low");
    step(most_steps);
    open_dialog("/high");
    for (uint32_t i = 0; i < most_steps; i++) {
        CHECK_EQ_U64(test, scrim_missing(slot_low) + scrim_missing(slot_high), jui_motion_full);
        CHECK_EQ_U64(test, share_of(jui_draw_way, slot_low), jui_motion_full);
        step(1);
    }
    CHECK_EQ_U64(test, share_of(jui_draw_scrim, slot_low), UINT32_MAX);
    CHECK_EQ_U64(test, share_of(jui_draw_scrim, slot_high), 0);
    CHECK(test, reached(slot_high_button) && !reached(slot_low_button));
}

static void a_dialog_closed_on_its_way_starts_anew(ctest_t *test) {
    screen(records_motion_full);
    open_dialog("/low");
    uint32_t first = share_of(jui_draw_way, slot_low);
    step(3);
    CHECK(test, share_of(jui_draw_way, slot_low) > first && engine.frame.ways.moving);
    kit_data_flag(&engine, "/low", 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, share_of(jui_draw_way, slot_low), UINT32_MAX);
    CHECK_EQ_U64(test, share_of(jui_draw_scrim, slot_low), UINT32_MAX);
    CHECK(test, !engine.frame.ways.moving);
    CHECK_EQ_U64(test, engine.open_count, 0);
    open_dialog("/low");
    CHECK_EQ_U64(test, share_of(jui_draw_way, slot_low), first);
}

CTEST_SUITE("engine_overlay_way",
            { "a_dialog_comes_step_by_step_and_then_rests", a_dialog_comes_step_by_step_and_then_rests },
            { "a_dialog_that_stands_never_comes_again", a_dialog_that_stands_never_comes_again },
            { "a_dialog_stands_at_once_with_reduced_motion", a_dialog_stands_at_once_with_reduced_motion },
            { "a_dialog_closed_on_its_way_starts_anew", a_dialog_closed_on_its_way_starts_anew },
            { "one_scrim_takes_over_from_the_other", one_scrim_takes_over_from_the_other })
