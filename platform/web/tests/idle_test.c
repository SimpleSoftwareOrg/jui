#include "ctest/ctest.h"
#include <string.h>
#include "core/core.h"

#include "core/engine/engine.h"
#include "platform/web/host/host.h"
#include "kit.h"
#include "records/records.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    call_limit = 64,
    slot_root = 0,
    slot_first,
    slot_second,
    slot_label,
    slot_note,
    slot_photo,
    rows = 40,
    screen_height = 300,
    one_scale = 1024,
    far_side = 180,
    first_y = 10,
    second_y = 50,
    note_y = 110,
    empty_y = 290,
    most_eased = 20,
    most_pressed = 45,
    ease_frames = 14,
    ease_begins = 17,
    cursor_kinds = 255,
    full_queue = host_command_capacity
};

static uint32_t cursors;
static uint32_t cursor;
static uint32_t image_number;
static uint32_t image_size;

static void put_controls(void) {
    static const uint32_t label = slot_label;
    static const uint32_t list[] = {slot_first, slot_second, slot_note, slot_photo};
    kit_component(slot_root, "root", "Column");
    kit_children(slot_root, list, 4);
    kit_component(slot_first, "first", "Button");
    kit_children(slot_first, &label, 1);
    kit_component(slot_second, "second", "Button");
    kit_children(slot_second, &label, 1);
    kit_component(slot_label, "label", "Text");
    kit_property(slot_label, "text", "Go");
    kit_component(slot_note, "note", "TextField");
    kit_property(slot_note, "label", "Note");
    kit_property(slot_note, "value", "wwwwwwwwwwww");
    kit_component(slot_photo, "photo", "Image");
    kit_property(slot_photo, "url", "photo.png");
}

static void take(uint32_t *draws) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t *command = commands + i * host_command_words;
        *draws += command[0] == host_op_draw ? 1 : 0;
        cursors += command[0] == host_op_cursor ? 1 : 0;
        cursor = command[0] == host_op_cursor ? command[1] : cursor;
        image_number = command[0] == host_op_picture ? command[3] : image_number;
        image_size = command[0] == host_op_picture ? command[4] : image_size;
    }
}

static bool frame_drawn_once(void) {
    uint32_t ignored = 0;
    uint32_t answer = jui_core_frame_batch;
    uint32_t calls = 0;
    bool drawn = false;
    while ((answer & jui_core_frame_batch) != 0 && calls < call_limit) {
        answer = jui_web_frame();
        drawn = drawn || (answer & jui_core_frame_drawn) != 0;
        take(&ignored);
        calls++;
    }
    return drawn;
}

static uint32_t run(void) {
    uint32_t draws = 0;
    uint32_t calls = 0;
    for (uint32_t answer = jui_web_frame(); answer != 0 && calls < call_limit; answer = jui_web_frame()) {
        take(&draws);
        calls++;
        if ((answer & jui_core_frame_again) != 0) {
            kit_tick();
        }
    }
    take(&draws);
    return calls < call_limit ? draws : UINT32_MAX;
}

static bool drew(uint32_t draws) {
    return draws > 0 && draws != UINT32_MAX;
}

static uint32_t move_to(uint32_t left, uint32_t top) {
    kit_open();
    kit_pointer(records_pointer_move, left, top, 0);
    (void)kit_send();
    return run();
}

static void put_motion(uint32_t motion) {
    RecordsPreferences *wish = kit_start(records_kind_preferences);
    wish->time = kit_time();
    wish->motion = motion;
    wish->text_scale = 100;
    kit_close();
}

static void themed_screen(uint32_t theme, uint32_t motion) {
    kit_set_time(0);
    jui_web_start();
    (void)jui_web_theme(theme, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len);
    kit_open();
    put_motion(motion);
    kit_viewport(200, screen_height, one_scale);
    kit_surface();
    put_controls();
    (void)kit_send();
    (void)run();
}

static void screen(void) {
    themed_screen(JUI_THEME_ID_ANT, records_motion_reduced);
}

static void rest_on_first(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, move_to(50, first_y), 1);
    CHECK_EQ_U64(test, move_to(51, first_y), 0);
}

static void moves_inside_one_control_draw_nothing(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, move_to(50, empty_y), 0);
    CHECK_EQ_U64(test, move_to(50, first_y), 1);
    for (uint32_t i = 0; i < 10; i++) {
        CHECK_EQ_U64(test, move_to(51 + i, first_y), 0);
    }
    CHECK_EQ_U64(test, move_to(50, second_y), 1);
    CHECK_EQ_U64(test, move_to(50, empty_y), 1);
    CHECK_EQ_U64(test, move_to(60, empty_y), 0);
}

static void an_idle_move_answers_zero(ctest_t *test) {
    rest_on_first(test);
    kit_open();
    kit_pointer(records_pointer_move, 60, first_y, 0);
    CHECK_EQ_U64(test, kit_send(), 1);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK_EQ_U64(test, host_command_count(), 0);
}

static void the_cursor_is_sent_only_when_it_changes(ctest_t *test) {
    screen();
    cursors = 0;
    (void)move_to(50, first_y);
    CHECK_EQ_U64(test, cursor & cursor_kinds, jui_cursor_pointer);
    CHECK_EQ_U64(test, cursors, 1);
    (void)move_to(52, first_y);
    (void)move_to(50, second_y);
    CHECK_EQ_U64(test, cursors, 1);
    (void)move_to(50, note_y);
    CHECK_EQ_U64(test, cursor & cursor_kinds, jui_cursor_text);
    (void)move_to(50, empty_y);
    CHECK_EQ_U64(test, cursor & cursor_kinds, jui_cursor_default);
    CHECK_EQ_U64(test, cursors, 3);
    CHECK_EQ_U64(test, cursor >> jui_core_cursor_closed_shift, jui_ways_all & ~(uint32_t)jui_way_down);
}

static void before_the_window_is_known_no_way_is_closed(ctest_t *test) {
    kit_set_time(0);
    jui_web_start();
    cursors = 0;
    (void)run();
    CHECK_EQ_U64(test, cursors, 0);
}

static void the_first_frame_draws(ctest_t *test) {
    kit_set_time(0);
    jui_web_start();
    (void)run();
    jui_web_start();
    CHECK(test, drew(move_to(50, first_y)));
}

static void a_theme_change_beside_a_move_draws(ctest_t *test) {
    rest_on_first(test);
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_DENSITY_COMFORTABLE), 1);
    CHECK(test, drew(move_to(52, first_y)));
}

static void a_dark_scheme_beside_a_move_draws(ctest_t *test) {
    rest_on_first(test);
    kit_open();
    RecordsPreferences *wish = kit_start(records_kind_preferences);
    wish->time = kit_time();
    wish->scheme = records_scheme_dark;
    wish->text_scale = 100;
    kit_close();
    kit_pointer(records_pointer_move, 52, first_y, 0);
    CHECK_EQ_U64(test, kit_send(), 2);
    CHECK(test, drew(run()));
}

static void new_text_beside_a_move_draws_with_its_glyphs(ctest_t *test) {
    rest_on_first(test);
    kit_open();
    kit_pointer(records_pointer_move, 52, first_y, 0);
    kit_property(slot_label, "text", "Quiz");
    kit_pointer(records_pointer_move, 53, first_y, 0);
    CHECK_EQ_U64(test, kit_send(), 3);
    CHECK(test, drew(run()));
    CHECK_EQ_U64(test, move_to(54, first_y), 0);
}

static void a_late_image_draws(ctest_t *test) {
    screen();
    CHECK(test, image_size != 0);
    CHECK_EQ_U64(test, move_to(50, empty_y), 0);
    CHECK_EQ_U64(test, jui_web_image_ready(image_number, 1), 1);
    CHECK_EQ_U64(test, move_to(52, empty_y), 1);
}

static void a_late_font_draws(ctest_t *test) {
    rest_on_first(test);
    jui_web_font_clear();
    CHECK(test, drew(move_to(52, first_y)));
}

static void a_resize_or_a_cleared_canvas_draws(ctest_t *test) {
    rest_on_first(test);
    kit_open();
    kit_viewport(180, screen_height, one_scale);
    kit_pointer(records_pointer_move, 52, first_y, 0);
    CHECK_EQ_U64(test, kit_send(), 2);
    CHECK_EQ_U64(test, run(), 1);
    kit_open();
    kit_viewport(180, screen_height, one_scale);
    CHECK_EQ_U64(test, kit_send(), 1);
    CHECK_EQ_U64(test, run(), 1);
    jui_web_redraw();
    CHECK_EQ_U64(test, run(), 1);
    CHECK_EQ_U64(test, run(), 0);
}

static uint32_t pointer_to(uint32_t phase, uint32_t left, uint32_t top) {
    kit_open();
    kit_pointer(phase, left, top, phase == records_pointer_up ? 0 : 1);
    (void)kit_send();
    return run();
}

static void a_press_a_held_move_and_a_release_draw_what_changed(ctest_t *test) {
    rest_on_first(test);
    CHECK(test, drew(pointer_to(records_pointer_down, 52, first_y)));
    CHECK_EQ_U64(test, pointer_to(records_pointer_move, 52, first_y), 0);
    CHECK(test, drew(pointer_to(records_pointer_up, 52, first_y)));
    CHECK(test, drew(pointer_to(records_pointer_down, 50, note_y)));
    CHECK_EQ_U64(test, pointer_to(records_pointer_up, 50, note_y), 0);
}

static uint32_t run_to_rest(void) {
    uint32_t draws = run();
    for (uint32_t i = 0; i < call_limit && jui_web_wake_ms() != 0; i++) {
        kit_tick_at(kit_time() + (uint64_t)jui_web_wake_ms() * 1000);
        draws += run();
    }
    return draws;
}

static void tap_eases_then_rests(ctest_t *test, uint32_t theme) {
    themed_screen(theme, records_motion_full);
    uint32_t pressed = pointer_to(records_pointer_down, 50, first_y);
    uint32_t released = pointer_to(records_pointer_up, 50, first_y) + run_to_rest();
    CHECK(test, drew(pressed) && pressed <= most_eased);
    CHECK(test, released > 1 && released <= most_pressed);
    CHECK_EQ_U64(test, run(), 0);
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
}

static uint32_t release_drawn_every(uint64_t step) {
    themed_screen(JUI_THEME_ID_ANT, records_motion_full);
    (void)pointer_to(records_pointer_down, 50, first_y);
    kit_open();
    kit_pointer(records_pointer_up, 50, first_y, 0);
    (void)kit_send();
    uint32_t draws = frame_drawn_once() ? 1 : 0;
    for (uint32_t i = 0; i < call_limit; i++) {
        kit_tick_at(kit_time() + step);
        draws += frame_drawn_once() ? 1 : 0;
    }
    return draws;
}

static void colours_of_release(uint64_t begun, uint64_t digests[ease_frames]) {
    themed_screen(JUI_THEME_ID_ANT, records_motion_full);
    kit_tick_at(begun);
    (void)pointer_to(records_pointer_down, 50, first_y);
    kit_open();
    kit_pointer(records_pointer_up, 50, first_y, 0);
    (void)kit_send();
    for (uint32_t i = 0; i < ease_frames; i++) {
        (void)frame_drawn_once();
        digests[i] = (uint64_t)jui_web_digest(1) << 32 | jui_web_digest(0);
        kit_tick_at(kit_time() + 16667);
    }
}

static void an_ease_is_the_same_at_any_time(ctest_t *test) {
    uint64_t first[ease_frames];
    uint64_t other[ease_frames];
    colours_of_release(1000000, first);
    CHECK(test, first[0] != first[1] && first[1] != first[2]);
    for (uint32_t i = 1; i <= ease_begins; i++) {
        colours_of_release(i == ease_begins ? UINT32_MAX - 60000ULL : 1000000ULL + i * 1027ULL, other);
        CHECK(test, memcmp(first, other, sizeof first) == 0);
    }
}

static void a_fast_screen_draws_an_ease_no_more_often(ctest_t *test) {
    uint32_t usual = release_drawn_every(16667);
    uint32_t fast = release_drawn_every(8333);
    CHECK(test, usual > 1 && usual <= most_pressed);
    CHECK(test, fast <= usual + 1);
}

static void a_tap_eases_then_rests(ctest_t *test) {
    tap_eases_then_rests(test, JUI_THEME_ID_ANT);
    tap_eases_then_rests(test, JUI_THEME_ID_MATERIAL);
}

static void a_button_on_a_crowded_page_eases(ctest_t *test) {
    uint32_t list[rows];
    uint32_t parts[rows];
    for (uint32_t i = 0; i < rows; i++) {
        list[i] = slot_note;
        parts[i] = i == 0 ? slot_first : slot_label;
    }
    themed_screen(JUI_THEME_ID_ANT, records_motion_full);
    kit_open();
    kit_component(slot_root, "root", "List");
    kit_children(slot_root, list, rows);
    kit_component(slot_note, "note", "Row");
    kit_children(slot_note, parts, rows);
    (void)kit_send();
    (void)run();
    uint32_t eased = move_to(10, first_y);
    CHECK(test, eased > 2 && eased <= most_eased);
}

static void a_press_between_moves_is_never_skipped(ctest_t *test) {
    rest_on_first(test);
    kit_open();
    kit_pointer(records_pointer_down, 52, first_y, 1);
    kit_pointer(records_pointer_up, 52, first_y, 0);
    kit_pointer(records_pointer_move, 53, first_y, 0);
    CHECK_EQ_U64(test, kit_send(), 3);
    CHECK(test, drew(run()));
}

static void focus_and_typing_beside_moves_draw(ctest_t *test) {
    screen();
    kit_open();
    kit_pointer(records_pointer_down, 50, note_y, 1);
    kit_pointer(records_pointer_up, 50, note_y, 0);
    CHECK_EQ_U64(test, kit_send(), 2);
    CHECK(test, drew(run()));
    (void)move_to(51, note_y);
    CHECK_EQ_U64(test, move_to(52, note_y), 0);
    kit_open();
    RecordsText *typed = kit_start(records_kind_text);
    typed->phase = records_text_commit;
    typed->text = kit_text("a");
    kit_close();
    kit_pointer(records_pointer_move, 53, note_y, 0);
    CHECK_EQ_U64(test, kit_send(), 2);
    CHECK(test, drew(run()));
}

static void a_draw_that_failed_is_drawn_again(ctest_t *test) {
    rest_on_first(test);
    for (uint32_t i = 0; i < full_queue; i++) {
        (void)host_cursor(0);
    }
    kit_open();
    kit_pointer(records_pointer_move, 50, second_y, 0);
    CHECK_EQ_U64(test, kit_send(), 1);
    CHECK_EQ_U64(test, jui_web_frame() & jui_core_frame_drawn, 0);
    host_commands_clear();
    CHECK(test, drew(move_to(51, second_y)));
    CHECK_EQ_U64(test, move_to(52, second_y), 0);
}

static void put_list(void) {
    static uint32_t list[rows];
    for (uint32_t i = 0; i < rows; i++) {
        list[i] = slot_label;
    }
    kit_component(slot_root, "root", "List");
    kit_children(slot_root, list, rows);
    kit_component(slot_label, "label", "Text");
    kit_property(slot_label, "text", "Go");
    RecordsPreferences *wish = kit_start(records_kind_preferences);
    wish->time = kit_time();
    wish->text_scale = 100;
    wish->scroll = records_scroll_desktop;
    kit_close();
}

static void a_scrollbar_under_the_mouse_draws(ctest_t *test) {
    kit_set_time(0);
    jui_web_start();
    kit_open();
    kit_viewport(200, screen_height, one_scale);
    kit_surface();
    put_list();
    (void)kit_send();
    (void)run();
    CHECK_EQ_U64(test, move_to(50, 250), 0);
    uint32_t before = jui_web_digest(0);
    uint32_t widened = move_to(198, 250);
    CHECK(test, widened > 1 && widened <= 16);
    CHECK_EQ_U64(test, jui_web_digest(0), before);
    CHECK_EQ_U64(test, move_to(198, 251), 0);
    uint32_t thinned = move_to(50, 251);
    CHECK(test, thinned > 1 && thinned <= 16);
}

static uint32_t draws_while_held(ctest_t *test, uint32_t top) {
    for (uint32_t frame = 0; frame < 3; frame++) {
        kit_tick();
        (void)run();
    }
    kit_open();
    kit_pointer(records_pointer_down, 50, top, 1);
    CHECK_EQ_U64(test, kit_send(), 1);
    CHECK(test, frame_drawn_once());
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
    for (uint32_t step = 0; step < 120; step++) {
        kit_tick();
        CHECK(test, !frame_drawn_once());
    }
    kit_open();
    kit_pointer(records_pointer_move, 50, top, 1);
    CHECK_EQ_U64(test, kit_send(), 1);
    uint32_t drawn = frame_drawn_once() ? 1 : 0;
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
    return drawn;
}

static void a_held_press_draws_only_when_the_page_says_it_is_held(ctest_t *test) {
    screen();
    kit_tick_at(1000000);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK_EQ_U64(test, draws_while_held(test, first_y), 0);
    (void)pointer_to(records_pointer_up, 50, first_y);
    CHECK_EQ_U64(test, draws_while_held(test, note_y), 1);
}

CTEST_SUITE("web_idle",
            { "moves_inside_one_control_draw_nothing", moves_inside_one_control_draw_nothing },
            { "an_idle_move_answers_zero", an_idle_move_answers_zero },
            { "before_the_window_is_known_no_way_is_closed", before_the_window_is_known_no_way_is_closed },
            { "the_cursor_is_sent_only_when_it_changes", the_cursor_is_sent_only_when_it_changes },
            { "the_first_frame_draws", the_first_frame_draws },
            { "a_theme_change_beside_a_move_draws", a_theme_change_beside_a_move_draws },
            { "a_dark_scheme_beside_a_move_draws", a_dark_scheme_beside_a_move_draws },
            { "new_text_beside_a_move_draws_with_its_glyphs", new_text_beside_a_move_draws_with_its_glyphs },
            { "a_late_image_draws", a_late_image_draws },
            { "a_late_font_draws", a_late_font_draws },
            { "a_resize_or_a_cleared_canvas_draws", a_resize_or_a_cleared_canvas_draws },
            { "a_button_on_a_crowded_page_eases", a_button_on_a_crowded_page_eases },
            { "a_tap_eases_then_rests", a_tap_eases_then_rests },
            { "an_ease_is_the_same_at_any_time", an_ease_is_the_same_at_any_time },
            { "a_fast_screen_draws_an_ease_no_more_often", a_fast_screen_draws_an_ease_no_more_often },
            { "a_press_a_held_move_and_a_release_draw_what_changed", a_press_a_held_move_and_a_release_draw_what_changed },
            { "a_press_between_moves_is_never_skipped", a_press_between_moves_is_never_skipped },
            { "focus_and_typing_beside_moves_draw", focus_and_typing_beside_moves_draw },
            { "a_draw_that_failed_is_drawn_again", a_draw_that_failed_is_drawn_again },
            { "a_scrollbar_under_the_mouse_draws", a_scrollbar_under_the_mouse_draws },
            { "a_held_press_draws_only_when_the_page_says_it_is_held", a_held_press_draws_only_when_the_page_says_it_is_held })
