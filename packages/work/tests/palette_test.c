#include "kit.h"

#include <string.h>

#include "ctest/ctest.h"

static void rows_before_first_letter(ctest_t *test) {
    static const RowSpec rows[] = {{"costs", "Costs", "Monthly", "Pages", "Ctrl+K", "item"}};
    setup_scene(true, "");
    data_rows(rows, 1);
    frame_at(0);
    CHECK_EQ_U64(test, failures, 0);
    CHECK(test, draws_text("Costs"));
    CHECK(test, draws_text("Pages"));
    CHECK(test, draws_text("Ctrl+K"));
}

static void enter_takes_what_the_person_saw(ctest_t *test) {
    static const RowSpec first[] = {{"safe", "Safe item", 0, 0, 0, 0}};
    static const RowSpec swapped[] = {{"danger", "Other item", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(first, 1);
    frame_at(0);
    frame_at(settle_ms);
    data_rows(swapped, 1);
    frame_at(0);
    frame_at(short_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 0);
    CHECK(test, data_flag("/open"));
    CHECK(test, data_is_text("/chosen", ""));
    frame_at(again_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count("danger"), 1);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is_text("/chosen", "danger"));
}

static void sixty_rows_page_down_reaches_end(ctest_t *test) {
    setup_scene(true, "");
    data_numbered_rows(60);
    frame_at(0);
    frame_at(settle_ms);
    for (uint32_t i = 0; i < 20; i++) {
        send_key(key_page_down, 0);
        frame_at(0);
    }
    CHECK(test, draws_text("Item 59"));
    jui_engine_outbox_clear(&engine);
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count("row-59"), 1);
    CHECK(test, data_is_text("/chosen", "row-59"));
}

static void ten_letters_in_a_second_send_at_most_nine_queries(ctest_t *test) {
    static const char *const letters = "abcdefghij";
    char word[4] = {0};
    setup_scene(true, "");
    frame_at(0);
    jui_engine_outbox_clear(&engine);
    for (uint32_t i = 0; i < 10; i++) {
        word[0] = letters[i];
        send_text(records_text_commit, word);
        frame_at(i < 9 ? 100 : 120);
    }
    frame_at(150);
    uint32_t sent = action_count("abcdefghij");
    CHECK(test, sent >= 1 && sent <= 9);
    CHECK(test, data_is_text("/query", "abcdefghij"));
}

static void open_from_button(const RowSpec *rows, uint32_t count) {
    setup_scene(false, "");
    data_rows(rows, count);
    frame_at(0);
    send_key(key_tab, 0);
    frame_at(0);
    data_bool("/open", true);
    frame_at(0);
    frame_at(settle_ms);
}

static void tap_ground(void) {
    send_pointer(records_pointer_down, 4, 4);
    send_pointer(records_pointer_up, 4, 4);
    frame_at(0);
}

static void focus_returns_on_close(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    open_from_button(rows, 1);
    uint32_t btn = jui_component_row(&engine.tables, slot_btn);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_palette));
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    send_key(key_escape, 0);
    frame_at(0);
    CHECK(test, !data_flag("/open"));
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    tap_ground();
    CHECK(test, !data_flag("/open"));
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    data_bool("/open", false);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.row, btn);
}

static void choice_stays_on_key_when_rows_inserted_before(ctest_t *test) {
    static const RowSpec initial[] = {{"first", "First", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    static const RowSpec shifted[] = {{"zero", "Zero", 0, 0, 0, 0}, {"first", "First", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    static const RowSpec removed[] = {{"zero", "Zero", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(initial, 2);
    frame_at(0);
    send_key(key_down, 0);
    frame_at(0);
    data_rows(shifted, 3);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "second"));
    data_bool("/open", true);
    frame_at(0);
    send_key(key_down, 0);
    frame_at(0);
    data_rows(removed, 2);
    frame_at(0);
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "zero"));
}

static void composing_enter_belongs_to_ime(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(rows, 1);
    frame_at(0);
    frame_at(settle_ms);
    send_text(records_text_preedit, "on");
    frame_at(0);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 0);
    CHECK(test, data_flag("/open"));
    send_text(records_text_commit, "on");
    frame_at(0);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, !data_flag("/open"));
}

static void closed_draws_nothing(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    setup_scene(false, "");
    data_rows(rows, 1);
    frame_at(0);
    uint32_t pal_row = jui_component_row(&engine.tables, slot_palette), draws = 0, targets = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        uint32_t node = engine.frame.draws[i].node;
        draws += node < engine.frame.nodes && engine.frame.row[node] == pal_row ? 1 : 0;
    }
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        targets += engine.frame.targets[i].row == pal_row ? 1 : 0;
    }
    CHECK_EQ_U64(test, failures | draws | targets | engine.frame.a11y_rows.count, 0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

CTEST_SUITE("palette", {"rows_before_first_letter", rows_before_first_letter},
            {"enter_takes_what_the_person_saw", enter_takes_what_the_person_saw},
            {"sixty_rows_page_down_reaches_end", sixty_rows_page_down_reaches_end},
            {"ten_letters_in_a_second_send_at_most_nine_queries", ten_letters_in_a_second_send_at_most_nine_queries},
            {"focus_returns_on_close", focus_returns_on_close},
            {"choice_stays_on_key_when_rows_inserted_before", choice_stays_on_key_when_rows_inserted_before},
            {"composing_enter_belongs_to_ime", composing_enter_belongs_to_ime},
            {"closed_draws_nothing", closed_draws_nothing})
