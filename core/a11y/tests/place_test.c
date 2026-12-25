#include <string.h>

#include "core/a11y/a11y.h"
#include "ctest/ctest.h"

enum { item_room = jui_a11y_update_bytes - (1 + jui_a11y_node_words + jui_a11y_row_positions) * 4 };

static JuiEngine engine;
static JuiA11yMirror mirror;

static void add_node(uint32_t node, uint32_t parent, uint32_t row, SdkPoint point) {
    JuiFrame *frame = &engine.frame;
    frame->row[node] = row;
    frame->item[node] = UINT32_MAX;
    frame->parent[node] = parent;
    frame->point[node] = point;
    frame->size[node] = sdk_size(100, 20);
    frame->nodes = node + 1;
}

static void add_entry(uint32_t node, uint32_t role, const char *name) {
    JuiFrame *frame = &engine.frame;
    JuiA11y *entry = &frame->a11y[frame->a11y_count++];
    uint32_t length = (uint32_t)strlen(name);
    memcpy(frame->text + frame->text_used, name, length);
    *entry = (JuiA11y){node, role, 0, frame->text_used, length, frame->text_used + length, 0};
    frame->text_used += length;
}

static uint32_t word_at(uint32_t index) {
    uint32_t word = 0;
    memcpy(&word, mirror.bytes + index * sizeof word, sizeof word);
    return word;
}

static void numbered(uint32_t role, uint32_t list_flags) {
    jui_a11y_reset(&mirror);
    memset(&engine, 0, sizeof engine);
    engine.focus.row = UINT32_MAX;
    add_node(0, UINT32_MAX, 1, sdk_point(0, 0));
    add_node(1, 0, 2, sdk_point(10, 20));
    add_node(2, 0, 3, sdk_point(10, 50));
    engine.frame.first[0] = 1;
    engine.frame.count[0] = 2;
    add_entry(0, sdk_role_list, "");
    add_entry(1, sdk_role_button, "Pay");
    add_entry(2, role, "Agree");
    engine.frame.a11y[0].flags = list_flags;
    engine.frame.a11y[2].flags = sdk_a11y_current;
}

static void a_numbered_list_tells_the_place_of_its_texts(ctest_t *test) {
    uint32_t last = 1 + 2 * jui_a11y_node_words + 1;
    numbered(sdk_role_text, sdk_a11y_positioned);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 4), 0);
    CHECK_EQ_U64(test, word_at(last + 3), sdk_role_listitem);
    CHECK_EQ_U64(test, word_at(last + 4), sdk_a11y_current | sdk_a11y_positioned);
    CHECK_EQ_U64(test, word_at(last + jui_a11y_node_words), 2);
    CHECK_EQ_U64(test, word_at(last + jui_a11y_node_words + 1), 2);
    CHECK(test, memcmp(mirror.bytes + (last + jui_a11y_node_words + jui_a11y_row_positions) * 4, "Agree", 5) == 0);
}

static void describe(uint32_t node, const char *text) {
    JuiFrame *frame = &engine.frame;
    uint32_t length = (uint32_t)strlen(text);
    memcpy(frame->text + frame->text_used, text, length);
    frame->descriptions[frame->description_count++] = (JuiDescription){.node = node, .offset = frame->text_used, .length = length};
    frame->text_used += length;
}

static bool last_says(uint32_t words, const char *text) {
    uint32_t last = 1 + 2 * jui_a11y_node_words + 1;
    uint32_t length = (uint32_t)strlen(text);
    return memcmp(mirror.bytes + (last + words) * 4, text, length) == 0;
}

static void the_description_of_an_item_is_told_in_its_name(ctest_t *test) {
    uint32_t last = 1 + 2 * jui_a11y_node_words + 1;
    numbered(sdk_role_text, sdk_a11y_positioned);
    describe(2, "Done");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(last + 9), strlen("Agree, Done"));
    CHECK_EQ_U64(test, word_at(last + 10), 0);
    CHECK_EQ_U64(test, word_at(last + 11), 0);
    CHECK(test, last_says(jui_a11y_node_words + jui_a11y_row_positions, "Agree, Done"));
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    numbered(sdk_role_text, 0);
    describe(2, "Done");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(last + 9), strlen("Agree"));
    CHECK_EQ_U64(test, word_at(last + 11), strlen("Done"));
}

static void a_name_too_long_for_its_description_keeps_both_apart(ctest_t *test) {
    numbered(sdk_role_text, sdk_a11y_positioned);
    engine.frame.a11y_count = 0;
    static char long_name[item_room];
    memset(long_name, 'a', sizeof long_name - 1);
    add_entry(0, sdk_role_list, "");
    add_entry(2, sdk_role_text, long_name);
    engine.frame.a11y[0].flags = sdk_a11y_positioned;
    describe(2, "Done");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 9), item_room - 1);
    CHECK_EQ_U64(test, word_at(1 + 11), 1);
    CHECK(test, (word_at(1 + 4) & sdk_a11y_shortened) != 0);
}

static void only_a_text_of_a_numbered_list_has_a_place(ctest_t *test) {
    uint32_t last = 1 + 2 * jui_a11y_node_words + 1;
    numbered(sdk_role_checkbox, sdk_a11y_positioned);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(last + 3), sdk_role_checkbox);
    CHECK_EQ_U64(test, word_at(last + 4), sdk_a11y_current);
    numbered(sdk_role_text, 0);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(last + 3), sdk_role_text);
    CHECK_EQ_U64(test, word_at(last + 4), sdk_a11y_current);
}

CTEST_SUITE("place",
            { "a_numbered_list_tells_the_place_of_its_texts", a_numbered_list_tells_the_place_of_its_texts },
            { "the_description_of_an_item_is_told_in_its_name", the_description_of_an_item_is_told_in_its_name },
            { "a_name_too_long_for_its_description_keeps_both_apart", a_name_too_long_for_its_description_keeps_both_apart },
            { "only_a_text_of_a_numbered_list_has_a_place", only_a_text_of_a_numbered_list_has_a_place })
