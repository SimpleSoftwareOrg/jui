#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_level,
    slot_note,
    row_y = 16,
    left_x = 100,
    middle_x = 200,
    right_x = 380,
    note_y = 200,
    mouse = 100,
    another = 3,
    record_bytes = 128,
    step_us = 16000
};

typedef struct {
    uint32_t who;
    uint32_t left;
    uint32_t top;
} Place;

static JuiEngine engine;
static uint64_t now;

static void screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_level, slot_note};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_level, "level", "Slider");
    kit_bound(&engine, slot_level, "value", "/level");
    kit_number(&engine, slot_level, "max", 100);
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "note");
    kit_data_number(&engine, "/level", 0);
    now = step_us;
    jui_engine_frame(&engine);
}

static int32_t level(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_number(kit_node_of(&engine, slot_level), jui_basic_slider_value);
}

static bool sent(uint32_t phase, Place place) {
    static _Alignas(8) uint8_t bytes[record_bytes];
    RecordsWriter writer;
    records_writer_open(&writer, bytes, sizeof bytes, 1);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    record->phase = phase;
    record->pointer = place.who == mouse ? 0 : place.who;
    record->buttons = place.who == mouse ? 0 : records_button_touch;
    record->pos_x = (int32_t)place.left * jui_pointer_unit;
    record->pos_y = (int32_t)place.top * jui_pointer_unit;
    record->time = now += step_us;
    JuiBytes whole = {bytes, records_writer_finish(&writer)};
    return jui_engine_apply(&engine, whole) == jui_apply_ok;
}

static int32_t drags(uint32_t who, uint32_t left) {
    bool taken = sent(records_pointer_move, (Place){who, left, row_y});
    return taken ? level() : -1;
}

static int32_t takes(uint32_t who) {
    bool taken = sent(records_pointer_down, (Place){who, left_x, row_y});
    return taken ? drags(who, middle_x) : -1;
}

static bool near(int32_t value, int32_t wanted) {
    return value > wanted - 10 && value < wanted + 10;
}

static void a_second_finger_moves_and_ends_nothing(ctest_t *test) {
    screen();
    CHECK(test, near(takes(0), 50));
    int32_t held = level();
    CHECK(test, sent(records_pointer_down, (Place){1, right_x, note_y}));
    CHECK_EQ_U64(test, (uint64_t)drags(1, right_x), (uint64_t)held);
    CHECK(test, sent(records_pointer_up, (Place){1, right_x, row_y}));
    CHECK(test, sent(records_pointer_down, (Place){1, right_x, row_y}));
    CHECK(test, sent(records_pointer_cancel, (Place){1, right_x, row_y}));
    CHECK(test, engine.press.captured);
    CHECK(test, drags(0, right_x) > 90);
}

static void a_finger_that_stayed_starts_nothing_when_the_first_lifts(ctest_t *test) {
    screen();
    CHECK(test, near(takes(0), 50));
    int32_t held = level();
    CHECK(test, sent(records_pointer_down, (Place){1, right_x, row_y}));
    CHECK(test, sent(records_pointer_up, (Place){0, middle_x, row_y}));
    CHECK_EQ_U64(test, (uint64_t)drags(1, left_x), (uint64_t)held);
    CHECK_EQ_U64(test, engine.focus.hover_row, jui_row_none);
    CHECK(test, sent(records_pointer_down, (Place){another, left_x, row_y}));
    CHECK(test, drags(another, right_x) > 90);
    CHECK(test, drags(1, left_x) > 90);
}

static void a_lone_finger_works_after_a_lift_that_never_came(ctest_t *test) {
    for (uint32_t lost = 0; lost <= another; lost += another) {
        screen();
        CHECK(test, near(takes(lost), 50));
        CHECK(test, drags(lost, right_x) > 90);
        CHECK(test, near(takes(0), 50));
        CHECK(test, sent(records_pointer_up, (Place){0, middle_x, row_y}));
        CHECK(test, !engine.press.captured);
        CHECK(test, near(takes(another), 50));
    }
}

static void a_lone_finger_works_after_a_cancel_and_a_new_page(ctest_t *test) {
    screen();
    CHECK(test, near(takes(0), 50));
    CHECK(test, sent(records_pointer_cancel, (Place){0, 0, 0}));
    CHECK(test, near(takes(another), 50));
    kit_create(&engine);
    CHECK(test, sent(records_pointer_up, (Place){another, middle_x, row_y}));
    CHECK(test, !engine.drag.held);
}

static void a_page_that_goes_keeps_the_finger_that_is_down(ctest_t *test) {
    screen();
    CHECK(test, near(takes(another), 50));
    kit_delete(&engine);
    CHECK(test, engine.drag.held);
    CHECK_EQ_U64(test, engine.drag.follows, another);
    CHECK(test, sent(records_pointer_up, (Place){another, middle_x, row_y}));
    CHECK(test, !engine.drag.held);
}

static void a_mouse_moves_nothing_of_a_finger_and_takes_over_with_a_press(ctest_t *test) {
    screen();
    CHECK(test, near(takes(0), 50));
    CHECK(test, near(drags(mouse, right_x), 50));
    CHECK(test, sent(records_pointer_cancel, (Place){mouse, 0, 0}));
    CHECK(test, engine.press.captured);
    CHECK(test, near(takes(mouse), 50));
    CHECK(test, near(drags(0, right_x), 50));
    CHECK(test, sent(records_pointer_up, (Place){0, right_x, row_y}));
    CHECK(test, drags(mouse, right_x) > 90);
}

static void a_lone_finger_takes_over_from_a_mouse(ctest_t *test) {
    screen();
    CHECK(test, near(takes(mouse), 50));
    CHECK(test, drags(mouse, right_x) > 90);
    CHECK(test, takes(another) > 90);
    CHECK(test, near(takes(0), 50));
    CHECK(test, sent(records_pointer_up, (Place){mouse, right_x, row_y}));
    CHECK(test, drags(0, right_x) > 90);
}

CTEST_SUITE("fingers",
            { "a_second_finger_moves_and_ends_nothing", a_second_finger_moves_and_ends_nothing },
            { "a_finger_that_stayed_starts_nothing_when_the_first_lifts", a_finger_that_stayed_starts_nothing_when_the_first_lifts },
            { "a_lone_finger_works_after_a_lift_that_never_came", a_lone_finger_works_after_a_lift_that_never_came },
            { "a_lone_finger_works_after_a_cancel_and_a_new_page", a_lone_finger_works_after_a_cancel_and_a_new_page },
            { "a_page_that_goes_keeps_the_finger_that_is_down", a_page_that_goes_keeps_the_finger_that_is_down },
            { "a_mouse_moves_nothing_of_a_finger_and_takes_over_with_a_press", a_mouse_moves_nothing_of_a_finger_and_takes_over_with_a_press },
            { "a_lone_finger_takes_over_from_a_mouse", a_lone_finger_takes_over_from_a_mouse })
