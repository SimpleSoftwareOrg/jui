#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_editor,
    editor_catalog = 1,
    editor_hash = 0x5d17,
    wide_width = 300,
    narrow_width = 100,
    editor_height = 60,
    caret_height = 20,
    step_time = 2000000,
    tap_time = 10000
};

static JuiEngine engine;
static uint32_t flags_now;
static uint32_t style_now;
static uint32_t width_now;

static SdkSize editor_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(width_now, editor_height) : 0;
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw_width(node, 0, point, style_now);
    sdk_text_editor(node, 0, flags_now);
    sdk_focus(node, point, size);
    if (sdk_focused(node) != 0) {
        sdk_rect(point, sdk_size(1, caret_height), sdk_box_caret);
    }
}

static uint32_t editor_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        uint32_t index = sdk_text_hit(node, 0, style_now, argument);
        (void)sdk_text_edit(node, 0, sdk_edit_caret_to, index);
        return 1;
    }
    return kind == sdk_event_text && sdk_text_edit(node, 0, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
}

static const SdkComponent components[] = {{0, editor_measure, editor_paint, editor_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = editor_hash, .component_count = 1, .components = components};

static void open_editor(uint32_t width, uint32_t style, uint32_t flags, const char *text) {
    static const uint32_t root[] = {slot_editor};
    width_now = width;
    style_now = style;
    flags_now = flags;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, editor_catalog, "https://example.org/select-drag.json", editor_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_editor, editor_catalog, 0);
    kit_slot_bound(&engine, slot_editor, 0, "/text");
    kit_data_text(&engine, "/text", text);
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
    kit_click(&engine, 2, 2);
    jui_engine_frame(&engine);
}

static JuiBytes text_bytes(const char *text) {
    JuiBytes bytes = {(const uint8_t *)text, (uint32_t)strlen(text)};
    return bytes;
}

static KitPlace place_of(const char *text, uint32_t index, uint64_t time) {
    uint32_t spot = jui_host_text_point(text_bytes(text), style_now & sdk_pack_mask, width_now, index);
    return (KitPlace){sdk_left(spot) + 1, sdk_top(spot) + 2, time};
}

static bool text_is(const char *expected) {
    JuiBytes value = jui_data_text(&engine.data, jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), text_bytes("/text")));
    return kit_text_is(value, expected) != 0;
}

static uint64_t press_times(KitPlace place, uint32_t count) {
    uint64_t time = place.time;
    for (uint32_t i = 0; i < count; i++) {
        kit_pointer_at(&engine, records_pointer_down, (KitPlace){place.left, place.top, time});
        if (i + 1 < count) {
            kit_pointer_at(&engine, records_pointer_up, (KitPlace){place.left, place.top, time});
        }
    }
    return time;
}

static void shift_press(KitPlace place) {
    static _Alignas(records_align) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    record->phase = records_pointer_down;
    record->pos_x = (int32_t)place.left * jui_pointer_unit;
    record->pos_y = (int32_t)place.top * jui_pointer_unit;
    record->buttons = 1;
    record->modifiers = records_modifier_shift;
    record->time = place.time;
    (void)records_writer_finish(&writer);
    kit_raw(&engine, buffer, writer.used);
}

static void double_press_drag_right_selects_whole_words(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    KitPlace target = place_of(text, 13, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V"));
}

static void double_press_drag_left_selects_whole_words(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    KitPlace target = place_of(text, 2, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("V gamma"));
}

static void double_press_drag_right_then_back_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_pointer_at(&engine, records_pointer_move, place_of(text, 13, time + tap_time));
    KitPlace back = place_of(text, 8, time + 2 * tap_time);
    kit_pointer_at(&engine, records_pointer_move, back);
    kit_pointer_at(&engine, records_pointer_up, back);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V gamma"));
}

static void double_press_drag_right_then_left_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_pointer_at(&engine, records_pointer_move, place_of(text, 13, time + tap_time));
    KitPlace left = place_of(text, 2, time + 2 * tap_time);
    kit_pointer_at(&engine, records_pointer_move, left);
    kit_pointer_at(&engine, records_pointer_up, left);
    kit_type(&engine, "V");
    CHECK(test, text_is("V gamma"));
}

static void double_press_drag_left_then_right_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_pointer_at(&engine, records_pointer_move, place_of(text, 2, time + tap_time));
    KitPlace right = place_of(text, 13, time + 2 * tap_time);
    kit_pointer_at(&engine, records_pointer_move, right);
    kit_pointer_at(&engine, records_pointer_up, right);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V"));
}

static void double_press_drag_left_then_back_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_pointer_at(&engine, records_pointer_move, place_of(text, 2, time + tap_time));
    KitPlace back = place_of(text, 8, time + 2 * tap_time);
    kit_pointer_at(&engine, records_pointer_move, back);
    kit_pointer_at(&engine, records_pointer_up, back);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V gamma"));
}

static void triple_press_drag_keeps_all_selected(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 2, step_time), 3);
    KitPlace target = place_of(text, 7, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("V"));
}

static void single_press_drag_selects_by_letters(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 1);
    KitPlace target = place_of(text, 12, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha bVamma"));
}

static void masked_double_press_drag_keeps_all_selected(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, sdk_editor_masked, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    KitPlace target = place_of(text, 13, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("V"));
}

static void multiline_double_press_drag_selects_whole_words(ctest_t *test) {
    const char *text = "alpha beta\ngamma delta";
    open_editor(wide_width, sdk_style_body, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    KitPlace target = place_of(text, 19, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V"));
}

static void shift_press_after_double_press_extends_by_letters(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_pointer_at(&engine, records_pointer_up, place_of(text, 7, time));
    KitPlace target = place_of(text, 12, time + tap_time);
    shift_press(target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha Vamma"));
}

static void double_press_drag_after_scroll_keeps_first_word(ctest_t *test) {
    const char *text = "alpha beta gamma delta epsilon zeta";
    open_editor(narrow_width, sdk_style_body | sdk_text_one_line, 0, text);
    KitPlace first = place_of(text, 7, step_time);
    uint64_t time = press_times(first, 2);
    KitPlace far = {narrow_width - 2, first.top, time + tap_time};
    for (uint32_t i = 0; i < 6; i++) {
        kit_pointer_at(&engine, records_pointer_move, far);
        jui_engine_frame(&engine);
    }
    CHECK(test, engine.focus.anchor == 6 || engine.focus.caret == 6);
    KitPlace back = {first.left + 1, first.top, time + 2 * tap_time};
    kit_pointer_at(&engine, records_pointer_move, back);
    kit_pointer_at(&engine, records_pointer_up, back);
    CHECK_EQ_U64(test, engine.focus.anchor, 6);
    CHECK(test, engine.focus.caret >= 10);
}

static void finger_long_press_drag_extends_by_letters(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    KitPlace start = place_of(text, 7, step_time);
    kit_touch_at(&engine, records_pointer_down, start);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){start.left, start.top, step_time + tap_time});
    uint64_t hold = step_time + tap_time + jui_long_press_us;
    kit_touch_at(&engine, records_pointer_down, (KitPlace){start.left, start.top, step_time + tap_time});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){start.left, start.top, hold});
    CHECK_EQ_U64(test, engine.focus.clicks, 2);
    KitPlace target = place_of(text, 12, hold + tap_time);
    kit_touch_at(&engine, records_pointer_move, target);
    kit_touch_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha Vamma"));
}

static void double_press_on_space_run_keeps_space(ctest_t *test) {
    const char *text = "a   b";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 2, step_time), 2);
    kit_pointer_at(&engine, records_pointer_move, place_of(text, 0, time + tap_time));
    KitPlace right = place_of(text, 4, time + 2 * tap_time);
    kit_pointer_at(&engine, records_pointer_move, right);
    kit_pointer_at(&engine, records_pointer_up, right);
    kit_type(&engine, "V");
    CHECK(test, text_is("a V"));
}

static uint32_t beta_edge(const char *text, bool right) {
    uint32_t left = place_of(text, right ? 9 : 6, 0).left;
    while (left > 0 && left < wide_width) {
        uint32_t next = right ? left + 1 : left - 1;
        uint32_t index = jui_host_text_index(text_bytes(text), style_now & sdk_pack_mask, next);
        if (right ? index > 10 : index < 6) {
            return left;
        }
        left = next;
    }
    return left;
}

static void double_press_tremble_right_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint32_t top = place_of(text, 7, 0).top;
    uint32_t edge = beta_edge(text, true);
    uint64_t time = press_times((KitPlace){edge, top, step_time}, 2);
    KitPlace moved = {edge + 1, top, time + tap_time};
    kit_pointer_at(&engine, records_pointer_move, moved);
    kit_pointer_at(&engine, records_pointer_up, moved);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V gamma"));
}

static void double_press_tremble_left_keeps_word(ctest_t *test) {
    const char *text = "alpha beta gamma";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint32_t top = place_of(text, 7, 0).top;
    uint32_t edge = beta_edge(text, false);
    uint64_t time = press_times((KitPlace){edge, top, step_time}, 2);
    KitPlace moved = {edge - 1, top, time + tap_time};
    kit_pointer_at(&engine, records_pointer_move, moved);
    kit_pointer_at(&engine, records_pointer_up, moved);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V gamma"));
}

static void text_update_during_double_press_drag_reads_fresh_text(ctest_t *test) {
    const char *text = "alpha beta gamma";
    const char *updated = "alpha beta delta epsilon";
    open_editor(wide_width, sdk_style_body | sdk_text_one_line, 0, text);
    uint64_t time = press_times(place_of(text, 7, step_time), 2);
    kit_data_text(&engine, "/text", updated);
    jui_engine_frame(&engine);
    KitPlace target = place_of(updated, 13, time + tap_time);
    kit_pointer_at(&engine, records_pointer_move, target);
    kit_pointer_at(&engine, records_pointer_up, target);
    kit_type(&engine, "V");
    CHECK(test, text_is("alpha V epsilon"));
}

CTEST_SUITE("select_drag",
            { "double_press_drag_right_selects_whole_words", double_press_drag_right_selects_whole_words },
            { "double_press_drag_left_selects_whole_words", double_press_drag_left_selects_whole_words },
            { "double_press_drag_right_then_back_keeps_word", double_press_drag_right_then_back_keeps_word },
            { "double_press_drag_right_then_left_keeps_word", double_press_drag_right_then_left_keeps_word },
            { "double_press_drag_left_then_right_keeps_word", double_press_drag_left_then_right_keeps_word },
            { "double_press_drag_left_then_back_keeps_word", double_press_drag_left_then_back_keeps_word },
            { "triple_press_drag_keeps_all_selected", triple_press_drag_keeps_all_selected },
            { "single_press_drag_selects_by_letters", single_press_drag_selects_by_letters },
            { "masked_double_press_drag_keeps_all_selected", masked_double_press_drag_keeps_all_selected },
            { "multiline_double_press_drag_selects_whole_words", multiline_double_press_drag_selects_whole_words },
            { "shift_press_after_double_press_extends_by_letters", shift_press_after_double_press_extends_by_letters },
            { "double_press_drag_after_scroll_keeps_first_word", double_press_drag_after_scroll_keeps_first_word },
            { "finger_long_press_drag_extends_by_letters", finger_long_press_drag_extends_by_letters },
            { "double_press_on_space_run_keeps_space", double_press_on_space_run_keeps_space },
            { "double_press_tremble_right_keeps_word", double_press_tremble_right_keeps_word },
            { "double_press_tremble_left_keeps_word", double_press_tremble_left_keeps_word },
            { "text_update_during_double_press_drag_reads_fresh_text", text_update_during_double_press_drag_reads_fresh_text })
