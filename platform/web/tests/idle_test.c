#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "core/engine/engine.h"
#include "platform/web/host/host.h"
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
    far_side = 180,
    first_y = 10,
    second_y = 50,
    note_y = 110,
    empty_y = 290,
    pixel = 64,
    full_queue = host_command_capacity
};

static RecordsWriter writer;
static uint64_t clock_now;
static uint32_t cursors;
static uint32_t cursor;
static uint32_t image_origin;
static uint32_t image_size;

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void open_batch(void) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
}

static void close_record(void) {
    (void)records_writer_finish(&writer);
}

static uint32_t send(void) {
    return jui_web_accept(writer.used);
}

static void put_component(uint32_t slot, const char *identifier, const char *type) {
    RecordsComponent *component = start(records_kind_component);
    component->component = slot;
    component->type = RECORDS_NONE;
    component->component_id = text(identifier);
    component->type_name = text(type);
    close_record();
}

static void put_text(uint32_t slot, const char *key, const char *value) {
    RecordsProperty *property = start(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = text(key);
    property->text = text(value);
    close_record();
}

static void put_children(uint32_t slot, const uint32_t *list, uint32_t count) {
    RecordsChildren *children = start(records_kind_children);
    children->component = slot;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = count;
    children->key_name = text("children");
    children->list = records_writer_tail(&writer, list, count * (uint32_t)sizeof list[0]);
    close_record();
}

static void put_viewport(uint32_t width) {
    RecordsViewport *viewport = start(records_kind_viewport);
    viewport->width = width;
    viewport->height = 300;
    viewport->scale = 1024;
    close_record();
}

static void put_surface(void) {
    put_viewport(200);
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    close_record();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    close_record();
}

static void put_controls(void) {
    static const uint32_t label = slot_label;
    static const uint32_t list[] = {slot_first, slot_second, slot_note, slot_photo};
    put_component(slot_root, "root", "Column");
    put_children(slot_root, list, 4);
    put_component(slot_first, "first", "Button");
    put_children(slot_first, &label, 1);
    put_component(slot_second, "second", "Button");
    put_children(slot_second, &label, 1);
    put_component(slot_label, "label", "Text");
    put_text(slot_label, "text", "Go");
    put_component(slot_note, "note", "TextField");
    put_text(slot_note, "label", "Note");
    put_component(slot_photo, "photo", "Image");
    put_text(slot_photo, "url", "photo.png");
}

static void put_pointer(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons) {
    RecordsPointer *pointer = start(records_kind_pointer);
    clock_now += 16000;
    pointer->time = clock_now;
    pointer->phase = phase;
    pointer->pos_x = (int32_t)(left * pixel);
    pointer->pos_y = (int32_t)(top * pixel);
    pointer->buttons = buttons;
    close_record();
}

static void take(uint32_t *draws) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t *command = commands + i * host_command_words;
        *draws += command[0] == host_op_draw ? 1 : 0;
        cursors += command[0] == host_op_cursor ? 1 : 0;
        cursor = command[0] == host_op_cursor ? command[1] : cursor;
        image_origin = command[0] == host_op_atlas_image ? command[3] : image_origin;
        image_size = command[0] == host_op_atlas_image ? command[4] : image_size;
    }
}

static void tick_at(uint64_t time) {
    open_batch();
    RecordsFrame *frame = start(records_kind_frame);
    frame->time = time;
    close_record();
    (void)send();
}

static void tick(void) {
    clock_now += 16000;
    tick_at(clock_now);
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
            tick();
        }
    }
    take(&draws);
    return calls < call_limit ? draws : UINT32_MAX;
}

static bool drew(uint32_t draws) {
    return draws > 0 && draws != UINT32_MAX;
}

static uint32_t move_to(uint32_t left, uint32_t top) {
    open_batch();
    put_pointer(records_pointer_move, left, top, 0);
    (void)send();
    return run();
}

static void screen(void) {
    clock_now = 0;
    jui_web_start();
    (void)jui_web_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len);
    open_batch();
    put_surface();
    put_controls();
    (void)send();
    (void)run();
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
    open_batch();
    put_pointer(records_pointer_move, 60, first_y, 0);
    CHECK_EQ_U64(test, send(), 1);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK_EQ_U64(test, host_command_count(), 0);
}

static void the_cursor_is_sent_only_when_it_changes(ctest_t *test) {
    screen();
    cursors = 0;
    (void)move_to(50, first_y);
    CHECK_EQ_U64(test, cursor, jui_cursor_pointer);
    CHECK_EQ_U64(test, cursors, 1);
    (void)move_to(52, first_y);
    (void)move_to(50, second_y);
    CHECK_EQ_U64(test, cursors, 1);
    (void)move_to(50, note_y);
    CHECK_EQ_U64(test, cursor, jui_cursor_text);
    (void)move_to(50, empty_y);
    CHECK_EQ_U64(test, cursor, jui_cursor_default);
    CHECK_EQ_U64(test, cursors, 3);
}

static void the_first_frame_draws(ctest_t *test) {
    clock_now = 0;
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
    open_batch();
    RecordsPreferences *wish = start(records_kind_preferences);
    wish->time = clock_now;
    wish->scheme = records_scheme_dark;
    wish->text_scale = 100;
    close_record();
    put_pointer(records_pointer_move, 52, first_y, 0);
    CHECK_EQ_U64(test, send(), 2);
    CHECK(test, drew(run()));
}

static void new_text_beside_a_move_draws_with_its_glyphs(ctest_t *test) {
    rest_on_first(test);
    open_batch();
    put_pointer(records_pointer_move, 52, first_y, 0);
    put_text(slot_label, "text", "Quiz");
    put_pointer(records_pointer_move, 53, first_y, 0);
    CHECK_EQ_U64(test, send(), 3);
    CHECK(test, drew(run()));
    CHECK_EQ_U64(test, move_to(54, first_y), 0);
}

static void a_late_image_draws(ctest_t *test) {
    screen();
    CHECK(test, image_size != 0);
    CHECK_EQ_U64(test, move_to(50, empty_y), 0);
    CHECK_EQ_U64(test, jui_web_image_ready(image_origin, image_size, 1), 1);
    CHECK_EQ_U64(test, move_to(52, empty_y), 1);
}

static void a_late_font_draws(ctest_t *test) {
    rest_on_first(test);
    jui_web_font_clear();
    CHECK(test, drew(move_to(52, first_y)));
}

static void a_resize_or_a_cleared_canvas_draws(ctest_t *test) {
    rest_on_first(test);
    open_batch();
    put_viewport(180);
    put_pointer(records_pointer_move, 52, first_y, 0);
    CHECK_EQ_U64(test, send(), 2);
    CHECK_EQ_U64(test, run(), 1);
    open_batch();
    put_viewport(180);
    CHECK_EQ_U64(test, send(), 1);
    CHECK_EQ_U64(test, run(), 1);
    jui_web_redraw();
    CHECK_EQ_U64(test, run(), 1);
    CHECK_EQ_U64(test, run(), 0);
}

static void a_press_a_held_move_and_a_release_draw(ctest_t *test) {
    rest_on_first(test);
    static const uint32_t phases[] = {records_pointer_down, records_pointer_move, records_pointer_up};
    for (uint32_t i = 0; i < 3; i++) {
        open_batch();
        put_pointer(phases[i], 52, first_y, i < 2 ? 1 : 0);
        CHECK_EQ_U64(test, send(), 1);
        CHECK(test, drew(run()));
    }
}

static void a_press_between_moves_is_never_skipped(ctest_t *test) {
    rest_on_first(test);
    open_batch();
    put_pointer(records_pointer_down, 52, first_y, 1);
    put_pointer(records_pointer_up, 52, first_y, 0);
    put_pointer(records_pointer_move, 53, first_y, 0);
    CHECK_EQ_U64(test, send(), 3);
    CHECK(test, drew(run()));
}

static void focus_and_typing_beside_moves_draw(ctest_t *test) {
    screen();
    open_batch();
    put_pointer(records_pointer_down, 50, note_y, 1);
    put_pointer(records_pointer_up, 50, note_y, 0);
    CHECK_EQ_U64(test, send(), 2);
    CHECK(test, drew(run()));
    (void)move_to(51, note_y);
    CHECK_EQ_U64(test, move_to(52, note_y), 0);
    open_batch();
    RecordsText *typed = start(records_kind_text);
    typed->phase = records_text_commit;
    typed->text = text("a");
    close_record();
    put_pointer(records_pointer_move, 53, note_y, 0);
    CHECK_EQ_U64(test, send(), 2);
    CHECK(test, drew(run()));
}

static void a_draw_that_failed_is_drawn_again(ctest_t *test) {
    rest_on_first(test);
    for (uint32_t i = 0; i < full_queue; i++) {
        (void)host_cursor(0);
    }
    open_batch();
    put_pointer(records_pointer_move, 50, second_y, 0);
    CHECK_EQ_U64(test, send(), 1);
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
    put_component(slot_root, "root", "List");
    put_children(slot_root, list, rows);
    put_component(slot_label, "label", "Text");
    put_text(slot_label, "text", "Go");
    RecordsPreferences *wish = start(records_kind_preferences);
    wish->time = clock_now;
    wish->text_scale = 100;
    wish->scroll = records_scroll_desktop;
    close_record();
}

static void a_scrollbar_under_the_mouse_draws(ctest_t *test) {
    clock_now = 0;
    jui_web_start();
    open_batch();
    put_surface();
    put_list();
    (void)send();
    (void)run();
    CHECK_EQ_U64(test, move_to(50, 250), 0);
    uint32_t before = jui_web_digest(0);
    CHECK_EQ_U64(test, move_to(198, 250), 1);
    CHECK_EQ_U64(test, jui_web_digest(0), before);
    CHECK_EQ_U64(test, move_to(198, 251), 0);
    CHECK_EQ_U64(test, move_to(50, 251), 1);
}

static void a_timer_draws_only_when_it_is_due(ctest_t *test) {
    screen();
    clock_now = 1000000;
    tick_at(clock_now);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    open_batch();
    put_pointer(records_pointer_down, 50, first_y, 1);
    CHECK_EQ_U64(test, send(), 1);
    CHECK(test, frame_drawn_once());
    uint32_t left = jui_web_wake_ms();
    CHECK(test, left > 0 && left <= 516);
    uint32_t drawn = 0;
    for (uint32_t step = 0; step < 120; step++) {
        tick();
        drawn += frame_drawn_once() ? 1 : 0;
    }
    CHECK_EQ_U64(test, drawn, 1);
    CHECK_EQ_U64(test, jui_web_wake_ms(), 0);
}

CTEST_SUITE("web_idle",
            { "moves_inside_one_control_draw_nothing", moves_inside_one_control_draw_nothing },
            { "an_idle_move_answers_zero", an_idle_move_answers_zero },
            { "the_cursor_is_sent_only_when_it_changes", the_cursor_is_sent_only_when_it_changes },
            { "the_first_frame_draws", the_first_frame_draws },
            { "a_theme_change_beside_a_move_draws", a_theme_change_beside_a_move_draws },
            { "a_dark_scheme_beside_a_move_draws", a_dark_scheme_beside_a_move_draws },
            { "new_text_beside_a_move_draws_with_its_glyphs", new_text_beside_a_move_draws_with_its_glyphs },
            { "a_late_image_draws", a_late_image_draws },
            { "a_late_font_draws", a_late_font_draws },
            { "a_resize_or_a_cleared_canvas_draws", a_resize_or_a_cleared_canvas_draws },
            { "a_press_a_held_move_and_a_release_draw", a_press_a_held_move_and_a_release_draw },
            { "a_press_between_moves_is_never_skipped", a_press_between_moves_is_never_skipped },
            { "focus_and_typing_beside_moves_draw", focus_and_typing_beside_moves_draw },
            { "a_draw_that_failed_is_drawn_again", a_draw_that_failed_is_drawn_again },
            { "a_scrollbar_under_the_mouse_draws", a_scrollbar_under_the_mouse_draws },
            { "a_timer_draws_only_when_it_is_due", a_timer_draws_only_when_it_is_due })
