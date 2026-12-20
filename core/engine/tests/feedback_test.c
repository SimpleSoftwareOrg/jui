#include "core/frame/motion.h"
#include "core/host/host.h"
#include "theme/theme.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_button,
    slot_label,
    start_time = 1000000,
    press_left = 20,
    press_top = 30,
    millisecond = 1000
};

static JuiEngine engine;
static uint64_t clock_now;

static void button_screen(uint32_t theme, uint32_t motion) {
    bool chosen = jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)chosen;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 320, 80);
    kit_component(&engine, slot_root, "root", "Row");
    static const uint32_t children[] = {slot_button};
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_button, "go", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_action(&engine, slot_button, "go", "/went");
    kit_component(&engine, slot_label, "label", "Text");
    clock_now = start_time;
    kit_preferences(&engine, motion, records_scroll_android);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void pointer(uint32_t phase) {
    kit_pointer_at(&engine, phase, (KitPlace){press_left, press_top, clock_now});
}

static void tick(uint64_t milliseconds) {
    clock_now += milliseconds * millisecond;
    kit_tick(&engine, clock_now);
}

static const JuiDraw *feedback(void) {
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_feedback) {
            return &engine.frame.draws[i];
        }
    }
    return 0;
}

static uint32_t effect_of(const JuiDraw *draw) {
    return draw != 0 ? draw->style & jui_feedback_effect_mask : jui_effect_none;
}

static uint32_t alpha_of(const JuiDraw *draw) {
    return draw != 0 ? draw->style >> jui_feedback_alpha_shift & jui_feedback_byte : 0;
}

static uint32_t shape_of(const JuiDraw *draw) {
    return draw != 0 ? draw->style >> jui_feedback_shape_shift : 0;
}

static void ease_follows_the_theme_curve(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK_EQ_U64(test, jui_ease(0), 0);
    CHECK_EQ_U64(test, jui_ease(jui_motion_whole), jui_motion_whole);
    CHECK(test, jui_ease(250) > 500);
    CHECK(test, jui_ease(500) > jui_ease(250));
    CHECK_EQ_U64(test, jui_motion_progress(10, 5, 100), jui_motion_whole);
    CHECK_EQ_U64(test, jui_motion_progress(0, 50, 100), 500);
}

static uint32_t width_of(const JuiDraw *draw) {
    return draw != 0 ? sdk_width(draw->size) : 0;
}

static void material_ripple_grows_while_held(ctest_t *test) {
    button_screen(JUI_THEME_ID_MATERIAL, records_motion_full);
    CHECK(test, feedback() == 0);
    pointer(records_pointer_down);
    CHECK_EQ_U64(test, effect_of(feedback()), jui_effect_ripple);
    uint32_t start = width_of(feedback());
    CHECK(test, start > 0);
    CHECK(test, jui_engine_animating(&engine));
    tick(100);
    CHECK(test, width_of(feedback()) > start);
}

static void material_ripple_fades_after_release(ctest_t *test) {
    button_screen(JUI_THEME_ID_MATERIAL, records_motion_full);
    pointer(records_pointer_down);
    tick(300);
    CHECK_EQ_U64(test, alpha_of(feedback()), jui_host_token(sdk_token_press_opacity));
    CHECK(test, !jui_feedback_alive(&engine));
    pointer(records_pointer_up);
    tick(100);
    CHECK(test, alpha_of(feedback()) > 0);
    CHECK(test, alpha_of(feedback()) < jui_host_token(sdk_token_press_opacity));
    CHECK(test, jui_feedback_alive(&engine));
    tick(200);
    CHECK(test, feedback() == 0);
    CHECK(test, !jui_engine_animating(&engine));
}

static void material_ripple_starts_at_its_first_frame(ctest_t *test) {
    button_screen(JUI_THEME_ID_MATERIAL, records_motion_full);
    clock_now += 5000 * millisecond;
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){press_left, press_top, clock_now});
    kit_tick(&engine, clock_now);
    uint32_t first = width_of(feedback());
    tick(100);
    CHECK(test, width_of(feedback()) > first);
}

static void ant_click(void) {
    button_screen(JUI_THEME_ID_ANT, records_motion_full);
    pointer(records_pointer_down);
    tick(100);
    pointer(records_pointer_up);
}

static void ant_wave_waits_for_the_click(ctest_t *test) {
    button_screen(JUI_THEME_ID_ANT, records_motion_full);
    pointer(records_pointer_down);
    CHECK(test, feedback() == 0);
    tick(100);
    CHECK(test, feedback() == 0);
    pointer(records_pointer_up);
    CHECK(test, engine.focus.press.clicked);
    CHECK(test, jui_feedback_alive(&engine));
}

static void ant_wave_spreads_after_a_click(ctest_t *test) {
    ant_click();
    tick(100);
    const JuiDraw *wave = feedback();
    CHECK_EQ_U64(test, effect_of(wave), jui_effect_wave);
    uint32_t early = shape_of(wave);
    CHECK(test, early > 0);
    CHECK(test, alpha_of(wave) > 0);
    tick(200);
    CHECK(test, shape_of(feedback()) >= early);
    tick(200);
    CHECK(test, feedback() == 0);
    CHECK(test, !jui_engine_animating(&engine));
}

static void no_wave_when_the_press_is_not_a_click(ctest_t *test) {
    button_screen(JUI_THEME_ID_ANT, records_motion_full);
    pointer(records_pointer_down);
    tick(100);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){300, 70, clock_now});
    tick(100);
    CHECK(test, feedback() == 0);
}

static void reduced_motion_keeps_the_static_look(ctest_t *test) {
    button_screen(JUI_THEME_ID_MATERIAL, records_motion_reduced);
    pointer(records_pointer_down);
    CHECK(test, feedback() == 0);
    CHECK(test, !jui_feedback_alive(&engine));
    CHECK(test, engine.focus.pressed_row != jui_row_none);
    bool chosen = jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)chosen;
}

CTEST_SUITE("feedback",
           { "ease_follows_the_theme_curve", ease_follows_the_theme_curve },
           { "material_ripple_grows_while_held", material_ripple_grows_while_held },
           { "material_ripple_fades_after_release", material_ripple_fades_after_release },
           { "material_ripple_starts_at_its_first_frame", material_ripple_starts_at_its_first_frame },
           { "ant_wave_waits_for_the_click", ant_wave_waits_for_the_click },
           { "ant_wave_spreads_after_a_click", ant_wave_spreads_after_a_click },
           { "no_wave_when_the_press_is_not_a_click", no_wave_when_the_press_is_not_a_click },
           { "reduced_motion_keeps_the_static_look", reduced_motion_keeps_the_static_look })
