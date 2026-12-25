#include <string.h>

#include "core/a11y/a11y.h"
#include "ctest/ctest.h"

enum {
    long_bytes = 5000,
    part_bytes = 2000,
    rest_rounds = 20,
    node_head = jui_a11y_node_words * 4,
    node_room = jui_a11y_update_bytes - 4 - node_head,
    whole_letters = node_room - 2
};

static JuiEngine engine;
static JuiA11yMirror mirror;
static char long_text[long_bytes + 1];

static void add_node(uint32_t node, uint32_t parent, uint32_t row, SdkPoint point) {
    JuiFrame *frame = &engine.frame;
    frame->row[node] = row;
    frame->item[node] = UINT32_MAX;
    frame->parent[node] = parent;
    frame->point[node] = point;
    frame->size[node] = sdk_size(100, 20);
    frame->nodes = node + 1 > frame->nodes ? node + 1 : frame->nodes;
}

static void add_entry(uint32_t node, uint32_t role, const char *name) {
    JuiFrame *frame = &engine.frame;
    JuiA11y *entry = &frame->a11y[frame->a11y_count++];
    uint32_t length = (uint32_t)strlen(name);
    memcpy(frame->text + frame->text_used, name, length);
    *entry = (JuiA11y){node, role, 0, frame->text_used, length, frame->text_used + length, 0};
    frame->text_used += length;
}

static void screen(const char *label) {
    memset(&engine, 0, sizeof engine);
    engine.scale = 2048;
    engine.focus.row = UINT32_MAX;
    add_node(0, UINT32_MAX, 1, sdk_point(0, 0));
    add_node(1, 0, 2, sdk_point(10, 20));
    add_node(2, 0, 3, sdk_point(10, 50));
    add_entry(0, sdk_role_group, "");
    add_entry(1, sdk_role_button, label);
    add_entry(2, sdk_role_checkbox, "Agree");
    engine.frame.a11y[2].flags = sdk_a11y_has_checked;
    engine.frame.targets[0].node = 1;
    engine.frame.target_count = 1;
}

static uint32_t word_at(uint32_t index) {
    uint32_t word = 0;
    memcpy(&word, mirror.bytes + index * sizeof word, sizeof word);
    return word;
}

static void first_update_sends_every_node(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    uint32_t length = jui_a11y_update(&mirror, &engine);
    CHECK(test, length > 0);
    CHECK_EQ_U64(test, word_at(0), 3);
    uint32_t button = 1 + jui_a11y_node_words;
    CHECK_EQ_U64(test, word_at(button + 1), word_at(1));
    CHECK_EQ_U64(test, word_at(button + 3), sdk_role_button);
    CHECK_EQ_U64(test, word_at(button + 4), sdk_a11y_focusable);
    CHECK_EQ_U64(test, word_at(button + 5), 20);
    CHECK_EQ_U64(test, word_at(button + 6), 40);
    CHECK_EQ_U64(test, word_at(button + 9), 3);
    CHECK(test, memcmp(mirror.bytes + (button + jui_a11y_node_words) * 4, "Pay", 3) == 0);
}

static void unchanged_nodes_are_not_sent(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    screen("Paid");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 1);
    CHECK_EQ_U64(test, word_at(4), sdk_role_button);
}

static void focus_and_removal_are_sent(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    engine.focus.row = 2;
    engine.focus.item = UINT32_MAX;
    engine.frame.a11y_count = 2;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 2);
    CHECK_EQ_U64(test, word_at(5), sdk_a11y_focusable | sdk_a11y_focused);
    CHECK_EQ_U64(test, word_at(1 + jui_a11y_node_words + 1 + 4), sdk_a11y_removed);
}

static void what_a_pointer_opened_is_told_and_not_its_first_control(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Void");
    engine.focus.row = 2;
    engine.focus.item = UINT32_MAX;
    engine.focus.keyboard = jui_focus_opened;
    uint32_t button = 1 + jui_a11y_node_words;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_focusable | sdk_a11y_focused);
    CHECK_EQ_U64(test, word_at(button + 4), sdk_a11y_focusable);
    engine.focus.keyboard = jui_focus_shown;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 2);
    CHECK_EQ_U64(test, word_at(1 + 4), 0);
    CHECK_EQ_U64(test, word_at(button + 4), sdk_a11y_focusable | sdk_a11y_focused);
}

static void a_dialog_without_a_control_is_told_itself(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.frame.editor_node = UINT32_MAX;
    engine.focus.row = 1;
    engine.focus.item = UINT32_MAX;
    engine.focus.keyboard = jui_focus_opened;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_focusable | sdk_a11y_focused);
}

static void a_focused_control_that_is_disabled_stays_focused(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.focus.row = 2;
    engine.focus.item = UINT32_MAX;
    engine.frame.target_count = 0;
    engine.frame.a11y_count = 2;
    engine.frame.a11y[1].flags |= sdk_a11y_disabled;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    uint32_t button = 1 + jui_a11y_node_words;
    CHECK_EQ_U64(test, word_at(button + 4), sdk_a11y_disabled | sdk_a11y_focusable | sdk_a11y_focused);
}

static void a_full_update_is_finished_later(ctest_t *test) {
    jui_a11y_reset(&mirror);
    memset(&engine, 0, sizeof engine);
    for (uint32_t i = 0; i < 400; i++) {
        add_node(i, UINT32_MAX, i + 1, sdk_point(0, i));
        add_entry(i, sdk_role_text, "");
    }
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, mirror.pending);
    uint32_t sent = word_at(0);
    for (uint32_t round = 0; round < 8 && mirror.pending; round++) {
        CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
        sent += word_at(0);
    }
    CHECK_EQ_U64(test, sent, 400);
    CHECK(test, !mirror.pending);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
}

static void multiline_textboxes_are_sent_as_such(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.frame.a11y[1].role = sdk_role_textbox;
    engine.frame.a11y[2].role = sdk_role_textbox;
    engine.frame.a11y[2].flags = sdk_a11y_multiline;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    uint32_t first = 1 + jui_a11y_node_words;
    uint32_t second = first + jui_a11y_node_words + 1;
    CHECK_EQ_U64(test, word_at(first + 4) & sdk_a11y_multiline, 0);
    CHECK_EQ_U64(test, word_at(second + 4) & sdk_a11y_multiline, sdk_a11y_multiline);
}

static void same_row_in_other_contexts_gets_other_ids(ctest_t *test) {
    screen("Pay");
    add_node(3, 0, 4, sdk_point(0, 0));
    add_node(4, 0, 5, sdk_point(0, 40));
    add_node(1, 3, 2, sdk_point(10, 20));
    add_node(2, 4, 2, sdk_point(10, 50));
    engine.frame.context[1] = 7;
    engine.frame.context[2] = 8;
    engine.frame.a11y[2].role = sdk_role_button;
    engine.frame.a11y[2].flags = 0;
    jui_a11y_reset(&mirror);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    uint32_t first = word_at(1 + jui_a11y_node_words);
    uint32_t second = word_at(1 + 2 * jui_a11y_node_words + 1);
    CHECK_EQ_U64(test, word_at(0), 3);
    CHECK(test, first != second);
}

static void describe(uint32_t node, const char *text) {
    JuiFrame *frame = &engine.frame;
    uint32_t length = (uint32_t)strlen(text);
    memcpy(frame->text + frame->text_used, text, length);
    frame->descriptions[frame->description_count++] = (JuiDescription){node, frame->text_used, length};
    frame->text_used += length;
}

static void a_description_follows_name_and_value(ctest_t *test) {
    screen("Pay");
    describe(1, "Closes the order");
    jui_a11y_reset(&mirror);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    uint32_t button = 1 + jui_a11y_node_words;
    CHECK_EQ_U64(test, word_at(button + 9), 3);
    CHECK_EQ_U64(test, word_at(button + 11), 16);
    CHECK(test, memcmp(mirror.bytes + (button + jui_a11y_node_words) * 4, "PayCloses the order", 19) == 0);
    CHECK_EQ_U64(test, word_at(button + jui_a11y_node_words + 5 + 11), 0);
    engine.frame.descriptions[0].length = 6;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 1);
    CHECK_EQ_U64(test, word_at(1 + 11), 6);
}

static void add_row(uint32_t row, uint32_t column, uint32_t role, const char *name) {
    JuiFrame *frame = &engine.frame;
    JuiA11yRow *entry = &frame->a11y_rows.rows[frame->a11y_rows.count++];
    uint32_t length = (uint32_t)strlen(name);
    memcpy(frame->text + frame->text_used, name, length);
    *entry = (JuiA11yRow){row, 0, sdk_point(10, 50), sdk_size(100, 20), frame->text_used, {6, 100000}, {column & UINT16_MAX, 3}, length & UINT16_MAX,
                          2,   column & UINT16_MAX, role & UINT8_MAX, 0};
    frame->text_used += length;
}

static void package_rows_and_cells_are_sent(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    add_row(5, 0, sdk_role_row, "");
    add_row(5, 1, sdk_role_cell, "Latte");
    engine.frame.a11y_rows.rows[1].flags = sdk_a11y_active;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 5);
    uint32_t row = 1 + jui_a11y_node_words * 3 + 1 + 2;
    uint32_t cell = row + jui_a11y_node_words + jui_a11y_row_positions;
    CHECK_EQ_U64(test, word_at(row + 1), word_at(row - jui_a11y_node_words - 2));
    CHECK_EQ_U64(test, word_at(row + 3), sdk_role_row);
    CHECK_EQ_U64(test, word_at(row + 4), sdk_a11y_positioned);
    CHECK_EQ_U64(test, word_at(cell + 1), word_at(row));
    CHECK_EQ_U64(test, word_at(cell + 3), sdk_role_cell);
    CHECK_EQ_U64(test, word_at(cell + 4), sdk_a11y_positioned | sdk_a11y_active);
    CHECK_EQ_U64(test, word_at(cell + jui_a11y_node_words + 1), 100000);
    CHECK_EQ_U64(test, word_at(cell + jui_a11y_node_words + 2), 1);
    CHECK(test, memcmp(mirror.bytes + (cell + jui_a11y_node_words + jui_a11y_row_positions) * 4, "Latte", 5) == 0);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    engine.frame.a11y_rows.count = 1;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 1);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_removed);
}

static void numbered(uint32_t role, uint32_t list_flags) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.frame.first[0] = 1;
    engine.frame.count[0] = 2;
    engine.frame.a11y[0] = (JuiA11y){.role = sdk_role_list, .flags = list_flags};
    engine.frame.a11y[2].role = role;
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

static void children_read_in_drawn_order_when_asked(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    add_node(1, 0, 2, sdk_point(10, 80));
    uint32_t button = 1 + jui_a11y_node_words;
    uint32_t checkbox = button + jui_a11y_node_words + 1;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(button + 2), 0);
    CHECK_EQ_U64(test, word_at(checkbox + 2), 1);
    engine.frame.a11y[0].flags = sdk_a11y_drawn_order;
    jui_a11y_reset(&mirror);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(button + 2), 1);
    CHECK_EQ_U64(test, word_at(checkbox + 2), 0);
}

static void scroll_root(uint32_t remainder, int32_t over) {
    JuiScroll *scroll = &engine.frame.scrolls[0];
    memset(scroll, 0, sizeof *scroll);
    scroll->node = 0;
    scroll->rect = (JuiRect){sdk_point(0, 0), sdk_size(200, 100)};
    scroll->axis = sdk_axis_vertical;
    scroll->remainder = remainder;
    scroll->over = over;
    engine.frame.scroll_count = 1;
}

static int32_t signed_at(uint32_t index) {
    int32_t word = 0;
    memcpy(&word, mirror.bytes + index * sizeof word, sizeof word);
    return word;
}

static void boxes_follow_the_scrolls_sub_row_shift(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    add_row(5, 0, sdk_role_row, "");
    scroll_root(30, 0);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    uint32_t button = 1 + jui_a11y_node_words;
    uint32_t row = 1 + jui_a11y_node_words * 3 + 1 + 2;
    CHECK(test, signed_at(1 + 6) == 0);
    CHECK(test, signed_at(button + 5) == 20);
    CHECK(test, signed_at(button + 6) == -20);
    CHECK(test, signed_at(button + 8) == 40);
    CHECK(test, signed_at(row + 6) == 40);
}

static void boxes_follow_the_rubber_band(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    scroll_root(0, -12);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, signed_at(1 + jui_a11y_node_words + 6) == 64);
}

static void clip_on(uint32_t node, SdkPoint point, SdkSize size) {
    JuiFrame *frame = &engine.frame;
    frame->clips[frame->clip_count++] = (JuiRect){point, size};
    frame->inner[node] = frame->clip_count;
}

static void clipped_screen(void) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    clip_on(0, sdk_point(0, 0), sdk_size(60, 60));
    engine.frame.clip[1] = 1;
    engine.frame.inner[1] = 1;
    engine.frame.clip[2] = 1;
    engine.frame.inner[2] = 1;
}

static bool box_is(uint32_t entry, const int32_t *box) {
    uint32_t first = 1 + jui_a11y_node_words * entry + 5 + entry / 2;
    return signed_at(first) == box[0] && signed_at(first + 1) == box[1] && signed_at(first + 2) == box[2] && signed_at(first + 3) == box[3];
}

static void a_box_ends_where_its_container_does(ctest_t *test) {
    clipped_screen();
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, box_is(0, (const int32_t[]){0, 0, 200, 40}));
    CHECK(test, box_is(1, (const int32_t[]){20, 40, 100, 40}));
    CHECK(test, box_is(2, (const int32_t[]){20, 100, 100, 20}));
}

static void an_entry_out_of_view_stays_without_a_size(ctest_t *test) {
    clipped_screen();
    scroll_root(45, 0);
    engine.frame.point[2] = sdk_point(10, 500);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 3);
    CHECK(test, box_is(1, (const int32_t[]){20, 0, 100, 0}));
    CHECK(test, box_is(2, (const int32_t[]){20, 120, 100, 0}));
}

static void a_container_in_a_container_cuts_twice(ctest_t *test) {
    clipped_screen();
    clip_on(1, sdk_point(10, 20), sdk_size(100, 100));
    engine.frame.parent[2] = 1;
    engine.frame.clip[2] = 2;
    engine.frame.inner[2] = 2;
    add_row(5, 0, sdk_role_row, "");
    engine.frame.size[2] = sdk_size(20, 200);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, box_is(2, (const int32_t[]){20, 100, 40, 20}));
    uint32_t row = 1 + jui_a11y_node_words * 3 + 1 + 2 + 5;
    CHECK(test, signed_at(row + 1) == 100 && signed_at(row + 2) == 100 && signed_at(row + 3) == 20);
}

static void a_box_that_scrolls_is_its_window(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    scroll_root(30, 0);
    engine.frame.size[0] = sdk_size(200, 700);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, box_is(0, (const int32_t[]){0, 0, 400, 200}));
    engine.frame.scrolls[0].rect.point = sdk_point(5, 5);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, box_is(0, (const int32_t[]){0, 0, 400, 1400}));
}

static void what_is_painted_above_the_page_is_not_cut(ctest_t *test) {
    clipped_screen();
    engine.frame.clip[2] = jui_clip_layer;
    engine.frame.inner[2] = jui_clip_layer;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, box_is(2, (const int32_t[]){20, 100, 200, 40}));
}

static const char *repeated(const char *letter, uint32_t length) {
    uint32_t size = (uint32_t)strlen(letter);
    for (uint32_t i = 0; i < length; i++) {
        long_text[i] = letter[i % size];
    }
    long_text[length] = 0;
    return long_text;
}

static uint32_t rounds_to_rest(uint32_t *sent) {
    uint32_t rounds = 0;
    *sent = 0;
    do {
        (void)jui_a11y_update(&mirror, &engine);
        *sent += word_at(0);
        rounds++;
    } while (mirror.pending && rounds < rest_rounds);
    return rounds;
}

static void a_name_over_one_update_is_cut_and_marked(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.frame.a11y_count = 1;
    add_entry(1, sdk_role_button, repeated("noon\xe2\x82\xac", long_bytes));
    add_entry(2, sdk_role_checkbox, "Agree");
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, mirror.pending);
    CHECK_EQ_U64(test, word_at(0), 2);
    CHECK_EQ_U64(test, word_at(1 + jui_a11y_node_words + 3), sdk_role_checkbox);
    CHECK_EQ_U64(test, word_at(1 + jui_a11y_node_words + 4), 0);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(0), 1);
    CHECK_EQ_U64(test, word_at(1 + 3), sdk_role_button);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_focusable | sdk_a11y_shortened);
    CHECK_EQ_U64(test, word_at(1 + 9), whole_letters);
    CHECK(test, memcmp(mirror.bytes + 4 + node_head, long_text, whole_letters) == 0);
    CHECK(test, !mirror.pending);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    CHECK(test, !mirror.pending);
}

static void the_value_gives_way_before_the_description(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen(repeated("n", part_bytes));
    JuiA11y *entry = &engine.frame.a11y[1];
    entry->value_offset = entry->text_offset;
    entry->value_length = part_bytes;
    describe(1, repeated("d", part_bytes));
    uint32_t sent = 0;
    CHECK(test, rounds_to_rest(&sent) < rest_rounds);
    CHECK_EQ_U64(test, sent, 3);
    jui_a11y_reset(&mirror);
    engine.frame.a11y[0] = engine.frame.a11y[1];
    engine.frame.a11y_count = 1;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 9), part_bytes);
    CHECK_EQ_U64(test, word_at(1 + 10), node_room - 2 * part_bytes);
    CHECK_EQ_U64(test, word_at(1 + 11), part_bytes);
    CHECK(test, (word_at(1 + 4) & sdk_a11y_shortened) != 0);
    engine.frame.a11y[0].text_length = part_bytes + part_bytes / 2;
    engine.frame.a11y[0].value_length = part_bytes;
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK_EQ_U64(test, word_at(1 + 9), part_bytes + part_bytes / 2);
    CHECK_EQ_U64(test, word_at(1 + 10), 0);
    CHECK_EQ_U64(test, word_at(1 + 11), node_room - part_bytes - part_bytes / 2);
}

static void a_row_over_one_update_is_cut_and_marked(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    add_row(5, 0, sdk_role_row, repeated("r", long_bytes));
    add_row(6, 0, sdk_role_row, "Latte");
    uint32_t sent = 0;
    CHECK(test, rounds_to_rest(&sent) < rest_rounds);
    CHECK_EQ_U64(test, sent, 5);
    CHECK_EQ_U64(test, word_at(0), 1);
    CHECK_EQ_U64(test, word_at(1 + 3), sdk_role_row);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_positioned | sdk_a11y_shortened);
    CHECK_EQ_U64(test, word_at(1 + 9), node_room - jui_a11y_row_positions * 4);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
}

static void a_text_that_just_fits_is_whole(ctest_t *test) {
    jui_a11y_reset(&mirror);
    screen("Pay");
    engine.frame.a11y_count = 0;
    add_entry(1, sdk_role_button, repeated("f", node_room));
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), jui_a11y_update_bytes);
    CHECK_EQ_U64(test, word_at(1 + 9), node_room);
    CHECK_EQ_U64(test, word_at(1 + 4), sdk_a11y_focusable);
}

CTEST_SUITE("a11y",
            { "what_a_pointer_opened_is_told_and_not_its_first_control", what_a_pointer_opened_is_told_and_not_its_first_control },
            { "a_dialog_without_a_control_is_told_itself", a_dialog_without_a_control_is_told_itself },
            { "a_name_over_one_update_is_cut_and_marked", a_name_over_one_update_is_cut_and_marked },
            { "the_value_gives_way_before_the_description", the_value_gives_way_before_the_description },
            { "a_row_over_one_update_is_cut_and_marked", a_row_over_one_update_is_cut_and_marked },
            { "a_text_that_just_fits_is_whole", a_text_that_just_fits_is_whole },
            { "children_read_in_drawn_order_when_asked", children_read_in_drawn_order_when_asked },
            { "boxes_follow_the_scrolls_sub_row_shift", boxes_follow_the_scrolls_sub_row_shift },
            { "boxes_follow_the_rubber_band", boxes_follow_the_rubber_band },
            { "a_box_ends_where_its_container_does", a_box_ends_where_its_container_does },
            { "an_entry_out_of_view_stays_without_a_size", an_entry_out_of_view_stays_without_a_size },
            { "a_container_in_a_container_cuts_twice", a_container_in_a_container_cuts_twice },
            { "a_box_that_scrolls_is_its_window", a_box_that_scrolls_is_its_window },
            { "what_is_painted_above_the_page_is_not_cut", what_is_painted_above_the_page_is_not_cut },
            { "package_rows_and_cells_are_sent", package_rows_and_cells_are_sent },
            { "a_numbered_list_tells_the_place_of_its_texts", a_numbered_list_tells_the_place_of_its_texts },
            { "only_a_text_of_a_numbered_list_has_a_place", only_a_text_of_a_numbered_list_has_a_place },
            { "a_description_follows_name_and_value", a_description_follows_name_and_value },
            { "same_row_in_other_contexts_gets_other_ids", same_row_in_other_contexts_gets_other_ids },
            { "first_update_sends_every_node", first_update_sends_every_node },
            { "unchanged_nodes_are_not_sent", unchanged_nodes_are_not_sent },
            { "focus_and_removal_are_sent", focus_and_removal_are_sent },
            { "a_focused_control_that_is_disabled_stays_focused", a_focused_control_that_is_disabled_stays_focused },
            { "a_full_update_is_finished_later", a_full_update_is_finished_later },
            { "multiline_textboxes_are_sent_as_such", multiline_textboxes_are_sent_as_such })
