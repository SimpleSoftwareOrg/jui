#include "kit.h"

#include <string.h>

#include "ctest/ctest.h"

static const RowSpec three[] = {{"one", "One", 0, 0, 0, 0}, {"two", "Two", 0, 0, 0, 0}, {"three", "Three", 0, 0, 0, 0}};

static void show(const RowSpec *rows, uint32_t count) {
    setup_scene(true, "");
    data_rows(rows, count);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
}

static void press_row(uint32_t index, uint32_t held_ms) {
    const JuiA11yRow *row = find_role(sdk_role_option, index);
    uint32_t left = row != 0 ? sdk_left(row->point) + sdk_width(row->size) / 2 : 0;
    uint32_t top = row != 0 ? sdk_top(row->point) + sdk_height(row->size) / 2 : 0;
    send_pointer(records_pointer_down, left, top);
    frame_at(held_ms);
    send_pointer(records_pointer_up, left, top);
    frame_at(0);
}

static void press_enter(void) {
    send_key(key_enter, 0);
    frame_at(0);
}

static void a_press_takes_the_row_under_it(ctest_t *test) {
    for (uint32_t i = 0; i < 3; i++) {
        show(three, 3);
        press_row(i, short_ms);
        CHECK(test, data_is_text("/chosen", three[i].key));
        CHECK_EQ_U64(test, action_count(three[i].key), 1);
        CHECK(test, !data_flag("/open"));
    }
}

static void a_press_just_after_a_message_takes_no_other_row(ctest_t *test) {
    show(three, 3);
    data_text("/other", "new");
    frame_at(0);
    frame_at(short_ms);
    press_row(0, settle_ms);
    CHECK(test, data_is_text("/chosen", "one"));
    CHECK_EQ_U64(test, action_count("one"), 1);
}

static void a_press_on_rows_that_change_takes_nothing(ctest_t *test) {
    static const RowSpec other[] = {{"four", "Four", 0, 0, 0, 0}, {"five", "Five", 0, 0, 0, 0}, {"six", "Six", 0, 0, 0, 0}};
    show(three, 3);
    data_rows(other, 3);
    frame_at(0);
    press_row(0, settle_ms);
    CHECK(test, data_is_text("/chosen", ""));
    CHECK_EQ_U64(test, action_count(0), 0);
    CHECK(test, data_flag("/open"));
}

static void enter_waits_for_the_answer_to_new_letters(ctest_t *test) {
    show(three, 3);
    send_text(records_text_commit, "x");
    frame_at(short_ms);
    press_enter();
    CHECK(test, data_flag("/open"));
    CHECK(test, data_is_text("/chosen", ""));
    send_key(key_down, 0);
    press_enter();
    CHECK(test, data_is_text("/chosen", "two"));
    show(three, 3);
    send_text(records_text_commit, "ON");
    frame_at(short_ms);
    press_enter();
    CHECK(test, data_is_text("/chosen", "one"));
}

static void letters_are_asked_for_while_a_word_is_composed(ctest_t *test) {
    show(three, 3);
    send_text(records_text_preedit, "tw");
    frame_at(0);
    CHECK_EQ_U64(test, action_count("tw"), 1);
    CHECK(test, data_is_text("/query", "tw"));
}

static void the_down_key_passes_two_rows_with_one_key(ctest_t *test) {
    static const RowSpec twice[] = {{"same", "First", 0, 0, 0, 0}, {"same", "Second", 0, 0, 0, 0}, {"last", "Last", 0, 0, 0, 0}};
    show(twice, 3);
    send_key(key_down, 0);
    frame_at(0);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    const JuiA11yRow *second = find_role(sdk_role_option, 1);
    CHECK(test, first != 0 && (first->flags & sdk_a11y_active) == 0);
    CHECK(test, second != 0 && (second->flags & sdk_a11y_active) != 0);
    send_key(key_down, 0);
    press_enter();
    CHECK(test, data_is_text("/chosen", "last"));
}

CTEST_SUITE("palette_take", {"a_press_takes_the_row_under_it", a_press_takes_the_row_under_it},
            {"a_press_just_after_a_message_takes_no_other_row", a_press_just_after_a_message_takes_no_other_row},
            {"a_press_on_rows_that_change_takes_nothing", a_press_on_rows_that_change_takes_nothing},
            {"enter_waits_for_the_answer_to_new_letters", enter_waits_for_the_answer_to_new_letters},
            {"letters_are_asked_for_while_a_word_is_composed", letters_are_asked_for_while_a_word_is_composed},
            {"the_down_key_passes_two_rows_with_one_key", the_down_key_passes_two_rows_with_one_key})
