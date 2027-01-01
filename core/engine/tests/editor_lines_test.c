#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

#include <string.h>

enum {
    slot_root,
    slot_note,
    slot_after,
    key_enter = records_key_named_base + records_named_enter,
    key_up = records_key_named_base + records_named_arrow_up,
    key_down = records_key_named_base + records_named_arrow_down,
    key_home = records_key_named_base + records_named_home,
    key_end = records_key_named_base + records_named_end,
    key_page_down = records_key_named_base + records_named_page_down,
    key_page_up = records_key_named_base + records_named_page_up,
    key_undo = 'z',
    shift = records_modifier_shift,
    control = records_modifier_control,
    middle_start = 20,
    middle_caret = 27,
    middle_end = 39,
    text_end = 44,
    room = 4096,
    window_width = 200,
    window_height = 300
};

static const char lines[] = "aaaa bbbb cccc dddd eeee ffff gggg hhhh iiii";
static JuiEngine engine;

static void page(const char *variant, uint32_t height) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, height);
    uint32_t children[] = {slot_note, slot_after};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_note, "note", "TextField");
    kit_bound(&engine, slot_note, "value", "/note");
    kit_text(&engine, slot_note, "variant", variant);
    kit_component(&engine, slot_after, "after", "Text");
    kit_text(&engine, slot_after, "text", "aaaa bbbb cccc dddd eeee ffff gggg hhhh iiii jjjj kkkk llll mmmm nnnn oooo pppp qqqq rrrr ssss tttt uuuu vvvv wwww");
}

static void field(const char *variant, const char *text) {
    page(variant, window_height);
    kit_data_text(&engine, "/note", text);
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 16);
    kit_key(&engine, key_end, control);
    jui_engine_frame(&engine);
}

static uint32_t pressed(uint32_t key, uint32_t modifiers) {
    kit_key(&engine, key, modifiers);
    jui_engine_frame(&engine);
    return engine.focus.caret;
}

static JuiBytes held(void) {
    JuiEditState state;
    return jui_frame_edit_state(&engine, &state) ? state.text : (JuiBytes){0, 0};
}

static uint32_t height(void) {
    return sdk_height(engine.frame.size[kit_node_of(&engine, slot_note)]);
}

static JuiEditState after(uint32_t key, uint32_t modifiers) {
    JuiEditState state = {0};
    (void)pressed(key, modifiers);
    (void)jui_frame_edit_state(&engine, &state);
    return state;
}

static void the_edit_state_tells_how_far_the_caret_is_from_the_start(ctest_t *test) {
    field("longText", lines);
    JuiEditState last = after(key_end, control);
    CHECK_EQ_U64(test, sdk_top(last.caret_inside), 2 * sdk_height(last.caret.size));
    JuiEditState first = after(key_home, 0);
    CHECK_EQ_U64(test, sdk_left(first.caret_inside), 0);
    CHECK_EQ_U64(test, sdk_left(last.caret_inside), sdk_left(last.caret.point) - sdk_left(first.caret.point));
}

static void text_that_has_slid_counts_from_where_it_starts(ctest_t *test) {
    field("shortText", "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen");
    JuiEditState first = after(key_home, 0);
    CHECK_EQ_U64(test, first.caret_inside, 0);
    JuiEditState last = after(key_end, 0);
    uint32_t slid = engine.frame.text_shift;
    CHECK(test, slid > 0);
    CHECK_EQ_U64(test, sdk_left(last.caret_inside), slid + sdk_left(last.caret.point) - sdk_left(first.caret.point));
}

static void enter_starts_a_line_in_long_text(ctest_t *test) {
    field("longText", "one");
    uint32_t before = height();
    CHECK_EQ_U64(test, pressed(key_enter, 0), 4);
    CHECK(test, kit_text_is(held(), "one\n"));
    CHECK(test, height() > before);
    kit_type(&engine, "two");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held(), "one\ntwo"));
    CHECK_EQ_U64(test, pressed(key_enter, shift), 8);
    CHECK_EQ_U64(test, pressed(key_undo, control), 7);
    CHECK(test, kit_text_is(held(), "one\ntwo"));
}

static void enter_takes_the_place_of_the_selection(ctest_t *test) {
    field("longText", "one two");
    kit_key(&engine, 'a', control);
    CHECK_EQ_U64(test, pressed(key_enter, 0), 1);
    CHECK(test, kit_text_is(held(), "\n"));
    CHECK_EQ_U64(test, pressed(key_undo, control), 7);
    CHECK(test, kit_text_is(held(), "one two"));
}

static void a_held_enter_repeats(ctest_t *test) {
    field("longText", "");
    kit_key_held(&engine, key_enter);
    kit_key_held(&engine, key_enter);
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held(), "\n\n"));
}

static void enter_changes_nothing_on_one_line(ctest_t *test) {
    field("shortText", "one");
    CHECK_EQ_U64(test, pressed(key_enter, 0), 3);
    CHECK(test, kit_text_is(held(), "one"));
}

static void enter_leaves_a_full_field_as_it_is(ctest_t *test) {
    static char full[room + 1];
    memset(full, 'a', room);
    field("longText", full);
    CHECK_EQ_U64(test, pressed(key_enter, 0), room);
    CHECK(test, kit_text_is(held(), full));
}

static void home_and_end_stay_on_the_line(ctest_t *test) {
    field("longText", lines);
    engine.focus.caret = engine.focus.anchor = middle_caret;
    CHECK_EQ_U64(test, pressed(key_home, 0), middle_start);
    CHECK_EQ_U64(test, pressed(key_home, 0), middle_start);
    CHECK_EQ_U64(test, pressed(key_end, 0), middle_end);
    CHECK_EQ_U64(test, pressed(key_end, 0), middle_end);
    CHECK_EQ_U64(test, pressed(key_home, shift), middle_start);
    CHECK_EQ_U64(test, engine.focus.anchor, middle_end);
    CHECK_EQ_U64(test, pressed(key_home, control), 0);
    CHECK_EQ_U64(test, pressed(key_end, control), text_end);
}

static void end_of_a_cut_word_stays_on_its_line(ctest_t *test) {
    field("longText", "mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm");
    engine.focus.caret = engine.focus.anchor = 1;
    jui_engine_frame(&engine);
    uint32_t top = sdk_top(engine.frame.caret_rect.point);
    uint32_t end = pressed(key_end, 0);
    CHECK(test, end > 1 && end < 60);
    CHECK_EQ_U64(test, sdk_top(engine.frame.caret_rect.point), top);
    CHECK_EQ_U64(test, pressed(key_end, 0), end);
}

static void shift_up_and_down_select_a_line(ctest_t *test) {
    field("longText", lines);
    engine.focus.caret = engine.focus.anchor = middle_caret;
    uint32_t above = pressed(key_up, shift);
    CHECK(test, above > 0 && above < middle_start);
    CHECK_EQ_U64(test, engine.focus.anchor, middle_caret);
    CHECK_EQ_U64(test, pressed(key_down, shift), middle_caret);
    CHECK(test, pressed(key_down, shift) > middle_end);
    CHECK_EQ_U64(test, engine.focus.anchor, middle_caret);
}

static void one_line_selects_to_its_ends(ctest_t *test) {
    field("shortText", "one two");
    engine.focus.caret = engine.focus.anchor = 3;
    CHECK_EQ_U64(test, pressed(key_up, shift), 0);
    CHECK_EQ_U64(test, pressed(key_down, shift), 7);
    CHECK_EQ_U64(test, engine.focus.anchor, 3);
    CHECK_EQ_U64(test, pressed(key_home, 0), 0);
    CHECK_EQ_U64(test, pressed(key_end, 0), 7);
}

static void only_long_text_tells_of_lines(ctest_t *test) {
    JuiEditState state;
    field("longText", "");
    CHECK(test, jui_frame_edit_state(&engine, &state) && (state.flags & sdk_editor_lines) != 0);
    field("shortText", "");
    CHECK(test, jui_frame_edit_state(&engine, &state) && (state.flags & sdk_editor_lines) == 0);
}

static void page_down_in_a_field_moves_the_page(ctest_t *test) {
    static const char *const variants[] = {"shortText", "longText"};
    for (uint32_t i = 0; i < sizeof variants / sizeof variants[0]; i++) {
        page(variants[i], 100);
        kit_data_text(&engine, "/note", "one");
        jui_engine_frame(&engine);
        kit_click(&engine, 20, 16);
        jui_engine_frame(&engine);
        (void)pressed(key_page_down, 0);
        CHECK(test, engine.frame.scrolls[0].offset > 0);
        (void)pressed(key_page_up, 0);
        CHECK_EQ_U64(test, engine.frame.scrolls[0].offset, 0);
    }
}

static uint32_t left_over(uint32_t key) {
    (void)pressed(key, 0);
    return jui_engine_take_requests(&engine);
}

static void a_key_that_moves_nothing_is_told(ctest_t *test) {
    page("shortText", 100);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, left_over(key_page_up), 1u << sdk_key_page_up);
    CHECK_EQ_U64(test, left_over(key_home), 1u << sdk_key_home);
    CHECK_EQ_U64(test, left_over(key_down), 0);
    CHECK_EQ_U64(test, left_over(key_end), 0);
    CHECK_EQ_U64(test, left_over(key_end), 1u << sdk_key_end);
    CHECK_EQ_U64(test, left_over(key_page_down), 1u << sdk_key_page_down);
    CHECK_EQ_U64(test, left_over(key_enter), 0);
    CHECK_EQ_U64(test, left_over(key_page_up), 0);
}

static void a_page_that_fits_tells_of_every_scroll_key(ctest_t *test) {
    page("shortText", 2000);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, left_over(key_page_down), 1u << sdk_key_page_down);
    CHECK_EQ_U64(test, left_over(key_up), 1u << sdk_key_up);
    CHECK_EQ_U64(test, left_over(' '), 1u << sdk_key_page_down);
    CHECK_EQ_U64(test, left_over(key_enter), 0);
}

CTEST_SUITE("editor_lines",
            { "the_edit_state_tells_how_far_the_caret_is_from_the_start", the_edit_state_tells_how_far_the_caret_is_from_the_start },
            { "text_that_has_slid_counts_from_where_it_starts", text_that_has_slid_counts_from_where_it_starts },
            { "enter_starts_a_line_in_long_text", enter_starts_a_line_in_long_text },
            { "enter_takes_the_place_of_the_selection", enter_takes_the_place_of_the_selection },
            { "a_held_enter_repeats", a_held_enter_repeats },
            { "enter_changes_nothing_on_one_line", enter_changes_nothing_on_one_line },
            { "enter_leaves_a_full_field_as_it_is", enter_leaves_a_full_field_as_it_is },
            { "home_and_end_stay_on_the_line", home_and_end_stay_on_the_line },
            { "end_of_a_cut_word_stays_on_its_line", end_of_a_cut_word_stays_on_its_line },
            { "shift_up_and_down_select_a_line", shift_up_and_down_select_a_line },
            { "one_line_selects_to_its_ends", one_line_selects_to_its_ends },
            { "only_long_text_tells_of_lines", only_long_text_tells_of_lines },
            { "page_down_in_a_field_moves_the_page", page_down_in_a_field_moves_the_page },
            { "a_key_that_moves_nothing_is_told", a_key_that_moves_nothing_is_told },
            { "a_page_that_fits_tells_of_every_scroll_key", a_page_that_fits_tells_of_every_scroll_key })
