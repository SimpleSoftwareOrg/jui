#include <string.h>

#include "core/core.h"
#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/web/host/host.h"
#include "kit.h"
#include "records/records.h"
#include "render/render.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    tick_limit = 1000,
    uneven_limit = 4000,
    slot_root = 0,
    slot_label,
    slot_photo,
    rows = 400,
    few_rows = 40,
    width = 1170,
    height = 2100,
    phone_scale = 3072,
    other_scale = 2048,
    instance_bytes = 88,
    finger_x = 500,
    finger_y = 1500,
    finger_step = 48,
    moves = 8,
    ms_us = 1000,
    fade_limit = 40,
    glide_part = 60,
    long_step_ms = 100,
    long_text = 400
};

static uint64_t picture;
static uint64_t shown;
static uint32_t drawn;
static uint32_t twice;
static uint32_t updates;
static uint32_t calls_out;
static uint32_t image_origin;
static uint32_t image_size;

static const uint8_t *instances_at(uint32_t low) {
    uintptr_t base = 0;
    const uint64_t *anchor = &picture;
    memcpy(&base, &anchor, sizeof base);
    base = (base & ~(uintptr_t)UINT32_MAX) | low;
    const uint8_t *bytes = 0;
    memcpy(&bytes, &base, sizeof bytes);
    return bytes;
}

static void take_one(const uint32_t *command) {
    bool draw = command[0] == host_op_draw;
    bool image = command[0] == host_op_atlas_image;
    if (draw) {
        uint64_t seed = (command[4] & UINT16_MAX) == 0 ? command[3] : picture;
        picture = render_digest(seed, instances_at(command[1]), (size_t)command[2] * instance_bytes);
    }
    updates += command[0] == host_op_a11y ? 1 : 0;
    calls_out += command[0] == host_op_route ? 1 : 0;
    image_origin = image ? command[3] : image_origin;
    image_size = image ? command[4] : image_size;
}

static void take(void) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        take_one(commands + i * host_command_words);
    }
}

static bool frame(void) {
    uint32_t answer = jui_core_frame_batch;
    for (uint32_t calls = 0; (answer & jui_core_frame_batch) != 0 && calls < tick_limit; calls++) {
        answer = jui_web_frame();
        take();
        if ((answer & jui_core_frame_drawn) != 0) {
            twice += picture == shown ? 1 : 0;
            shown = picture;
            drawn++;
        }
    }
    return (answer & jui_core_frame_again) != 0;
}

static uint32_t run(void) {
    uint32_t ticks = 0;
    while (frame() && ticks < tick_limit) {
        kit_tick();
        ticks++;
    }
    return ticks;
}

static void put_rows(uint32_t profile, uint32_t count) {
    static uint32_t list[rows + 1];
    list[0] = slot_photo;
    for (uint32_t i = 1; i <= rows; i++) {
        list[i] = slot_label;
    }
    kit_component(slot_root, "root", "List");
    kit_children(slot_root, list, count + 1);
    kit_component(slot_label, "label", "Text");
    kit_property(slot_label, "text", "Go");
    kit_component(slot_photo, "photo", "Image");
    kit_property(slot_photo, "url", "photo.png");
    RecordsPreferences *wish = kit_start(records_kind_preferences);
    wish->time = kit_time();
    wish->text_scale = 100;
    wish->scroll = profile;
    kit_close();
}

static void list_screen(uint32_t profile, uint32_t count) {
    kit_set_time(0);
    jui_web_start();
    (void)jui_web_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len);
    kit_open();
    kit_viewport(width, height, phone_scale);
    kit_surface();
    put_rows(profile, count);
    (void)kit_send();
    (void)run();
}

static void finger(uint32_t phase, uint32_t top) {
    kit_open();
    kit_pointer(phase, finger_x, top, phase == records_pointer_up ? 0 : 1);
    (void)kit_send();
    (void)frame();
}

static void swipe(void) {
    drawn = 0;
    twice = 0;
    finger(records_pointer_down, finger_y);
    for (uint32_t i = 1; i <= moves; i++) {
        finger(records_pointer_move, finger_y - i * finger_step);
        kit_tick();
        (void)frame();
    }
    finger(records_pointer_up, finger_y - moves * finger_step);
}

static void a_swipe_draws_no_frame_twice(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_desktop, records_scroll_android, records_scroll_ios};
    static const uint32_t least[] = {moves, moves * 2, moves * 8};
    for (uint32_t i = 0; i < 3; i++) {
        list_screen(profiles[i], rows);
        swipe();
        CHECK(test, run() < tick_limit);
        CHECK(test, drawn >= least[i]);
        CHECK_EQ_U64(test, twice, 0);
    }
}

static void uneven_tick(void) {
    static const uint8_t steps[] = {1, 3, 2, 5, 1, 1, 4};
    static uint32_t next;
    kit_tick_at(kit_time() + (uint64_t)steps[next++ % sizeof steps] * ms_us);
}

static void a_glide_and_a_fade_at_uneven_steps_draw_no_frame_twice(ctest_t *test) {
    list_screen(records_scroll_ios, rows);
    swipe();
    uint32_t ticks = 0;
    while ((frame() || jui_web_wake_ms() > 0) && ticks < uneven_limit) {
        uneven_tick();
        ticks++;
    }
    CHECK(test, ticks < uneven_limit);
    CHECK(test, drawn > moves * 2);
    CHECK_EQ_U64(test, twice, 0);
}

static uint32_t left_out_of(ctest_t *test, uint32_t steps) {
    uint32_t left_out = 0;
    bool again = true;
    for (uint32_t i = 0; (again || jui_web_wake_ms() > 0) && i < steps; i++) {
        uneven_tick();
        uint32_t before = drawn;
        again = frame();
        if (drawn == before) {
            left_out++;
            jui_web_redraw();
            (void)frame();
            CHECK_EQ_U64(test, drawn, before + 1);
        }
    }
    return left_out;
}

static void a_frame_left_out_would_have_been_the_same(ctest_t *test) {
    list_screen(records_scroll_ios, rows);
    swipe();
    uint32_t gliding = left_out_of(test, glide_part);
    CHECK(test, gliding > 0);
    for (uint32_t i = 0; jui_web_wake_ms() == 0 && i < tick_limit; i++) {
        kit_tick_at(kit_time() + (uint64_t)long_step_ms * ms_us);
        (void)frame();
    }
    kit_tick_at(kit_time() + (uint64_t)jui_web_wake_ms() * ms_us);
    uint32_t fading = left_out_of(test, uneven_limit);
    CHECK(test, fading > 0);
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
    CHECK_EQ_U64(test, twice, gliding + fading);
}

static uint32_t glide_to_rest(uint32_t profile) {
    list_screen(profile, rows);
    swipe();
    (void)run();
    return jui_web_wake_ms();
}

static void sleeps_and_fades(ctest_t *test, uint32_t profile) {
    uint32_t left = glide_to_rest(profile);
    CHECK(test, left > 400 && left <= 500);
    kit_tick_at(kit_time() + 100 * ms_us);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK_EQ_U64(test, jui_web_wake_ms(), left - 100);
    drawn = 0;
    twice = 0;
    kit_tick_at(kit_time() + (uint64_t)(left - 100) * ms_us);
    uint32_t ticks = run();
    CHECK(test, ticks > 10 && ticks < fade_limit);
    CHECK(test, drawn > 10);
    CHECK_EQ_U64(test, twice, 0);
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
}

static void the_core_sleeps_while_the_bar_stands_still(ctest_t *test) {
    sleeps_and_fades(test, records_scroll_ios);
    sleeps_and_fades(test, records_scroll_android);
}

static void a_bar_without_motion_goes_in_one_frame(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_android, records_scroll_ios};
    for (uint32_t i = 0; i < 2; i++) {
        list_screen(profiles[i], rows);
        kit_open();
        RecordsPreferences *wish = kit_start(records_kind_preferences);
        wish->time = kit_time();
        wish->text_scale = 100;
        wish->scroll = profiles[i];
        wish->motion = records_motion_reduced;
        kit_close();
        (void)kit_send();
        (void)run();
        swipe();
        (void)run();
        uint32_t left = jui_web_wake_ms();
        CHECK(test, left > 0 && left <= 500);
        drawn = 0;
        kit_tick_at(kit_time() + (uint64_t)left * ms_us);
        bool more = frame();
        CHECK(test, !more);
        CHECK_EQ_U64(test, drawn, 1);
        CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
    }
}

static bool draws_now(void) {
    drawn = 0;
    (void)run();
    return drawn > 0;
}

static bool viewport_draws(uint32_t scale) {
    kit_open();
    kit_viewport(width, height, scale);
    (void)kit_send();
    return draws_now();
}

static void what_the_digest_does_not_hold_draws_in_the_sleep(ctest_t *test) {
    CHECK(test, glide_to_rest(records_scroll_ios) > 0);
    CHECK(test, !draws_now());
    CHECK(test, viewport_draws(phone_scale));
    CHECK(test, viewport_draws(other_scale));
    jui_web_redraw();
    CHECK(test, draws_now());
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_DENSITY_COMFORTABLE), 1);
    CHECK(test, draws_now());
    CHECK(test, image_size != 0);
    CHECK_EQ_U64(test, jui_web_image_ready(image_origin, image_size, 1), 1);
    CHECK(test, draws_now());
    jui_web_font_clear();
    CHECK(test, draws_now());
    CHECK(test, !draws_now());
}

static void a_long_mirror_update_finishes_without_drawing_again(ctest_t *test) {
    static char words[long_text];
    memset(words, 'G', sizeof words - 1);
    list_screen(records_scroll_desktop, few_rows);
    drawn = 0;
    updates = 0;
    kit_open();
    kit_property(slot_label, "text", words);
    (void)kit_send();
    CHECK(test, run() < tick_limit);
    CHECK(test, updates > 2);
    CHECK_EQ_U64(test, drawn, 1);
}

static void a_host_call_goes_out_with_a_frame_that_draws_nothing(ctest_t *test) {
    list_screen(records_scroll_desktop, few_rows);
    drawn = 0;
    calls_out = 0;
    sdk_scratch_clear();
    (void)sdk_scratch_put('a');
    sdk_route_changed(0, sdk_ref_scratch, sdk_route_push);
    kit_open();
    kit_pointer(records_pointer_move, finger_x, finger_y, 0);
    (void)kit_send();
    (void)run();
    CHECK_EQ_U64(test, drawn, 0);
    CHECK_EQ_U64(test, calls_out, 1);
}

CTEST_SUITE("web_glide",
            { "a_swipe_draws_no_frame_twice", a_swipe_draws_no_frame_twice },
            { "a_glide_and_a_fade_at_uneven_steps_draw_no_frame_twice", a_glide_and_a_fade_at_uneven_steps_draw_no_frame_twice },
            { "a_frame_left_out_would_have_been_the_same", a_frame_left_out_would_have_been_the_same },
            { "the_core_sleeps_while_the_bar_stands_still", the_core_sleeps_while_the_bar_stands_still },
            { "a_bar_without_motion_goes_in_one_frame", a_bar_without_motion_goes_in_one_frame },
            { "what_the_digest_does_not_hold_draws_in_the_sleep", what_the_digest_does_not_hold_draws_in_the_sleep },
            { "a_long_mirror_update_finishes_without_drawing_again", a_long_mirror_update_finishes_without_drawing_again },
            { "a_host_call_goes_out_with_a_frame_that_draws_nothing", a_host_call_goes_out_with_a_frame_that_draws_nothing })
