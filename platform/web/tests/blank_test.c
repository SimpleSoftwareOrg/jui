#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "core/replay/replay.h"
#include "kit.h"
#include "records/program.h"
#include "records/records.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    call_limit = 64,
    slot_root = 0,
    slot_line,
    slot_page,
    one_scale = 1024,
    lost_ms = 5000,
    us_per_ms = 1000,
    seen_ms = 200,
    side = 20,
    line_y = 50,
    page_y = 110,
    empty_y = 390,
    code_enter = records_key_named_base + records_named_enter,
    code_tab = records_key_named_base + records_named_tab
};

static void draw(void) {
    uint32_t answer = jui_web_frame();
    for (uint32_t calls = 0; answer != 0 && calls < call_limit; calls++) {
        (void)jui_web_commands_take();
        answer = jui_web_frame();
    }
    (void)jui_web_commands_take();
}

static bool taken(void) {
    uint32_t before = jui_web_replay_size();
    (void)kit_send();
    return jui_web_replay_size() > before;
}

static bool pointer(uint32_t phase, uint32_t top, uint64_t time) {
    kit_open();
    kit_set_time(time);
    kit_pointer(phase, side, top, 0);
    return taken();
}

static bool key(uint32_t code, uint32_t modifiers, uint64_t time) {
    kit_open();
    RecordsKey *record = kit_start(records_kind_key);
    record->time = time;
    record->phase = records_key_down;
    record->code = code;
    record->modifiers = modifiers;
    kit_close();
    return taken();
}

static void open_page(ctest_t *test) {
    static const uint32_t list[] = {slot_line, slot_page};
    jui_web_start();
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    kit_open();
    kit_viewport(300, 400, one_scale);
    kit_surface();
    kit_component(slot_root, "root", "Column");
    kit_children(slot_root, list, 2);
    kit_component(slot_line, "line", "TextField");
    kit_property(slot_line, "label", "Line");
    kit_component(slot_page, "page", "TextField");
    kit_property(slot_page, "label", "Page");
    kit_property(slot_page, "variant", "longText");
    kit_close();
    (void)kit_send();
    draw();
}

static void tap(ctest_t *test, uint32_t top) {
    CHECK(test, pointer(records_pointer_down, top, us_per_ms));
    CHECK(test, pointer(records_pointer_up, top, us_per_ms));
    draw();
}

static const uint64_t lost = (uint64_t)lost_ms * us_per_ms;
static const uint64_t dark = (uint64_t)(lost_ms + seen_ms) * us_per_ms;

static void a_press_on_a_blank_page_is_not_taken(ctest_t *test) {
    open_page(test);
    jui_web_device_lost(lost_ms);
    CHECK(test, pointer(records_pointer_down, line_y, lost));
    CHECK(test, pointer(records_pointer_up, line_y, dark));
    CHECK(test, !pointer(records_pointer_down, line_y, dark));
    CHECK(test, !pointer(records_pointer_move, page_y, dark));
    CHECK(test, !pointer(records_pointer_up, page_y, dark));
    CHECK(test, pointer(records_pointer_move, page_y, dark));
}

static void a_press_counts_again_from_the_first_picture_on(ctest_t *test) {
    open_page(test);
    jui_web_device_lost(lost_ms);
    draw();
    CHECK(test, !pointer(records_pointer_down, line_y, dark));
    jui_web_device_returned();
    CHECK(test, !pointer(records_pointer_up, line_y, dark));
    CHECK(test, !pointer(records_pointer_down, line_y, dark));
    draw();
    CHECK(test, !pointer(records_pointer_up, line_y, dark));
    CHECK(test, pointer(records_pointer_down, line_y, dark));
    CHECK(test, pointer(records_pointer_up, line_y, dark));
}

static void a_device_that_dies_before_a_picture_leaves_the_page_blank(ctest_t *test) {
    open_page(test);
    jui_web_device_lost(lost_ms);
    jui_web_device_returned();
    jui_web_device_lost(lost_ms + seen_ms);
    draw();
    CHECK(test, !pointer(records_pointer_down, line_y, dark));
}

static void a_key_counts_in_a_field_only(ctest_t *test) {
    open_page(test);
    tap(test, empty_y);
    jui_web_device_lost(lost_ms);
    CHECK(test, key(' ', 0, lost));
    CHECK(test, !key(' ', 0, dark));
    CHECK(test, !key(code_enter, 0, dark));
    CHECK(test, !key(code_tab, 0, dark));
}

static void enter_on_a_blank_page_breaks_a_line_and_never_sends(ctest_t *test) {
    open_page(test);
    tap(test, line_y);
    jui_web_device_lost(lost_ms);
    CHECK(test, key('a', 0, dark));
    CHECK(test, !key(code_enter, 0, dark));
    jui_web_device_returned();
    draw();
    CHECK(test, key(code_enter, 0, dark));
    tap(test, page_y);
    jui_web_device_lost(lost_ms);
    CHECK(test, key(code_enter, 0, dark));
    CHECK(test, key(code_enter, records_modifier_shift, dark));
    CHECK(test, !key(code_enter, records_modifier_control, dark));
}

static void bound(uint32_t slot, const char *key) {
    static RecordsProgramWriter writer;
    static uint8_t bytes[records_program_pool_bytes];
    static const char path[] = "/pin";
    records_program_reset(&writer);
    records_program_text(&writer, records_op_path, (const uint8_t *)path, sizeof path - 1);
    uint32_t length = records_program_finish(&writer, bytes, sizeof bytes);
    RecordsProperty *property = kit_start(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_program;
    property->key_name = kit_text(key);
    property->text = kit_tail(bytes, length);
    kit_close();
}

static void open_password(void) {
    kit_open();
    kit_component(slot_line, "line", "TextField");
    kit_property(slot_line, "label", "Line");
    kit_property(slot_line, "variant", "obscured");
    bound(slot_line, "value");
    kit_component(slot_page, "page", "Text");
    bound(slot_page, "text");
    kit_close();
    (void)kit_send();
    draw();
}

static bool holds(const uint8_t *bytes, uint32_t length, const char *text) {
    uint32_t size = (uint32_t)strlen(text);
    bool found = false;
    for (uint32_t i = 0; i + size <= length && !found; i++) {
        found = memcmp(bytes + i, text, size) == 0;
    }
    return found;
}

static void type(ctest_t *test, const char *text) {
    kit_open();
    RecordsText *record = kit_start(records_kind_text);
    record->time = dark;
    record->phase = records_text_commit;
    record->text = kit_text(text);
    kit_close();
    CHECK(test, taken());
    draw();
}

static void a_password_outlives_the_device_and_its_log_does_not_hold_it(ctest_t *test) {
    open_page(test);
    open_password();
    tap(test, line_y);
    type(test, "marker");
    jui_web_device_lost(lost_ms);
    draw();
    jui_web_device_returned();
    draw();
    type(test, "7");
    const JuiA11yMirror *mirror = jui_core_a11y();
    const JuiReplay *replay = jui_core_replay();
    CHECK(test, holds(mirror->bytes, sizeof mirror->bytes, "marker7"));
    CHECK(test, holds(replay->ring, sizeof replay->ring, "xxxxxx"));
    CHECK(test, !holds(replay->ring, sizeof replay->ring, "marker"));
}

CTEST_SUITE("blank",
            { "a_press_on_a_blank_page_is_not_taken", a_press_on_a_blank_page_is_not_taken },
            { "a_press_counts_again_from_the_first_picture_on", a_press_counts_again_from_the_first_picture_on },
            { "a_device_that_dies_before_a_picture_leaves_the_page_blank",
              a_device_that_dies_before_a_picture_leaves_the_page_blank },
            { "a_password_outlives_the_device_and_its_log_does_not_hold_it",
              a_password_outlives_the_device_and_its_log_does_not_hold_it },
            { "a_key_counts_in_a_field_only", a_key_counts_in_a_field_only },
            { "enter_on_a_blank_page_breaks_a_line_and_never_sends", enter_on_a_blank_page_breaks_a_line_and_never_sends })
