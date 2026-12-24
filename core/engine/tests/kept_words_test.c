#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_line,
    lines = jui_kept_cap + 1,
    last_word = jui_kept_words - 1
};

static JuiEngine engine;

static void show(uint32_t count) {
    static const uint32_t slots[] = {slot_line, slot_line + 1, slot_line + 2, slot_line + 3, slot_line + 4};
    kit_children(&engine, slot_root, slots, count);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void screen(void) {
    char name[] = "line_a";
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 600);
    kit_component(&engine, slot_root, "root", "Column");
    for (uint32_t i = 0; i < lines; i++) {
        name[sizeof name - 2] = (char)('a' + i);
        kit_component(&engine, slot_line + i, name, "Text");
        kit_text(&engine, slot_line + i, "text", name);
    }
    show(lines);
}

static uint32_t line(uint32_t index) {
    return kit_node_of(&engine, slot_line + index);
}

static void fill(ctest_t *test, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        CHECK_EQ_U64(test, sdk_set_word(line(i), last_word, i + 1), 1);
    }
}

static void words_belong_to_their_component(ctest_t *test) {
    screen();
    fill(test, 2);
    CHECK_EQ_U64(test, sdk_set_word(line(0), 0, 7), 1);
    CHECK_EQ_U64(test, sdk_word(line(0), 0), 7);
    CHECK_EQ_U64(test, sdk_word(line(0), last_word), 1);
    CHECK_EQ_U64(test, sdk_word(line(1), 0), 0);
    CHECK_EQ_U64(test, sdk_word(line(1), last_word), 2);
    CHECK_EQ_U64(test, sdk_set_word(line(0), jui_kept_words, 7), 0);
    CHECK_EQ_U64(test, sdk_word(line(0), jui_kept_words), 0);
    CHECK_EQ_U64(test, sdk_set_word(sdk_node_none, 0, 7), 0);
    CHECK_EQ_U64(test, sdk_word(sdk_node_none, 0), 0);
}

static void reading_takes_no_place(ctest_t *test) {
    screen();
    for (uint32_t i = 0; i < lines; i++) {
        CHECK_EQ_U64(test, sdk_word(line(i), 0), 0);
    }
    fill(test, jui_kept_cap);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static bool holds(uint32_t index) {
    uint32_t row = jui_component_row(&engine.tables, slot_line + index);
    bool found = false;
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        found = found || engine.tables.kept[i].owner == row;
    }
    return found;
}

static bool told(uint32_t from) {
    static const char words[] = "At most 4 kept choices in a frame; the rest is left out";
    JuiBytes bytes = jui_engine_outbox(&engine);
    bool found = false;
    for (uint32_t i = from; i + sizeof words - 1 <= bytes.length; i++) {
        found = found || memcmp(bytes.bytes + i, words, sizeof words - 1) == 0;
    }
    return found;
}

static void a_fifth_component_on_the_page_is_refused_and_told_once(ctest_t *test) {
    screen();
    fill(test, jui_kept_cap);
    CHECK_EQ_U64(test, sdk_set_word(line(jui_kept_cap), 0, 9), 0);
    CHECK_EQ_U64(test, sdk_word(line(jui_kept_cap), 0), 0);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        CHECK_EQ_U64(test, sdk_word(line(i), last_word), i + 1);
    }
    CHECK_EQ_U64(test, engine.frame.losses, 1u << jui_limit_kept);
    CHECK_EQ_U64(test, engine.frame.loss[jui_limit_kept].cap, jui_kept_cap);
    CHECK_EQ_U64(test, engine.frame.loss[jui_limit_kept].row, engine.frame.row[line(jui_kept_cap)]);
    uint32_t before = jui_engine_outbox(&engine).length;
    jui_engine_pictures_left(&engine, 0, 1);
    CHECK(test, told(before));
    before = jui_engine_outbox(&engine).length;
    jui_engine_pictures_left(&engine, 0, 1);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, before);
}

static void a_place_off_the_page_is_given_away(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, sdk_set_word(line(jui_kept_cap), last_word, 5), 1);
    fill(test, jui_kept_cap - 1);
    show(jui_kept_cap);
    CHECK_EQ_U64(test, sdk_set_word(line(jui_kept_cap - 1), last_word, 4), 1);
    show(lines);
    CHECK_EQ_U64(test, sdk_word(line(jui_kept_cap), last_word), 0);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        CHECK_EQ_U64(test, sdk_word(line(i), last_word), i + 1);
    }
}

static void check_free_place(ctest_t *test, uint32_t changed, uint32_t hidden) {
    const uint32_t shown[] = {slot_line + changed, slot_line + 1, slot_line + 2, slot_line + jui_kept_cap};
    screen();
    fill(test, jui_kept_cap);
    kit_component(&engine, slot_line + changed, "changed", "Column");
    kit_children(&engine, slot_root, shown, sizeof shown / sizeof shown[0]);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_set_word(line(jui_kept_cap), last_word, 5), 1);
    show(lines);
    CHECK_EQ_U64(test, sdk_word(line(hidden), last_word), hidden + 1);
    CHECK_EQ_U64(test, sdk_word(line(jui_kept_cap), last_word), 5);
}

static void a_free_place_is_taken_first(ctest_t *test) {
    check_free_place(test, 0, jui_kept_cap - 1);
    check_free_place(test, jui_kept_cap - 1, 0);
}

static void a_component_that_comes_back_finds_its_words(ctest_t *test) {
    screen();
    fill(test, 2);
    show(1);
    show(2);
    CHECK_EQ_U64(test, sdk_word(line(1), last_word), 2);
}

static void another_type_forgets_the_words(ctest_t *test) {
    screen();
    fill(test, 2);
    kit_component(&engine, slot_line, "line_a", "Text");
    CHECK(test, holds(0));
    kit_component(&engine, slot_line, "line_a", "Column");
    CHECK(test, !holds(0));
    CHECK(test, holds(1));
    kit_component(&engine, slot_line, "line_a", "Text");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_word(line(0), last_word), 0);
    CHECK_EQ_U64(test, sdk_word(line(1), last_word), 2);
}

static void a_new_session_has_no_words(ctest_t *test) {
    screen();
    fill(test, 2);
    screen();
    CHECK_EQ_U64(test, sdk_word(line(0), last_word), 0);
    CHECK(test, !holds(0) && !holds(1));
}

CTEST_SUITE("kept_words",
            { "words_belong_to_their_component", words_belong_to_their_component },
            { "reading_takes_no_place", reading_takes_no_place },
            { "a_fifth_component_on_the_page_is_refused_and_told_once", a_fifth_component_on_the_page_is_refused_and_told_once },
            { "a_place_off_the_page_is_given_away", a_place_off_the_page_is_given_away },
            { "a_free_place_is_taken_first", a_free_place_is_taken_first },
            { "a_component_that_comes_back_finds_its_words", a_component_that_comes_back_finds_its_words },
            { "another_type_forgets_the_words", another_type_forgets_the_words },
            { "a_new_session_has_no_words", a_new_session_has_no_words })
