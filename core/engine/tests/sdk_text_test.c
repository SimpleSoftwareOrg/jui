#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/window.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_slider,
    slot_hidden,
    too_many = 300
};

static JuiEngine engine;

static void put_text(const char *text) {
    sdk_scratch_clear();
    for (const char *cursor = text; *cursor != 0; cursor++) {
        uint32_t used = sdk_scratch_put((uint8_t)*cursor);
        (void)used;
    }
}

static bool text_at(const char *where, const char *text) {
    JuiBytes path = {(const uint8_t *)where, (uint32_t)strlen(where)};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static bool level_is(const char *text) {
    JuiBytes path = {(const uint8_t *)"/level", 6};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static void packages_read_bytes_and_row_fields(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    CHECK_EQ_U64(test, sdk_text_byte(text, jui_basic_text_text, 0), 'G');
    CHECK_EQ_U64(test, sdk_text_byte(text, jui_basic_text_text, 4), sdk_byte_end);
    put_text("label");
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_ref_scratch), 5);
    kit_text(&engine, slot_hidden, "text", "label");
    jui_frame_enter(&engine);
    sdk_row_key(text, jui_basic_text_text);
    uint32_t blue = sdk_row_field(node, jui_basic_slider_label, 1);
    uint32_t missing = sdk_row_field(node, jui_basic_slider_label, 2);
    CHECK_EQ_U64(test, sdk_text_length(node, blue), 4);
    CHECK_EQ_U64(test, sdk_text_byte(node, blue, 0), 'B');
    CHECK_EQ_U64(test, sdk_text_length(node, missing), 0);
    CHECK_EQ_U64(test, sdk_text_hash(node, blue), sdk_text_hash(node, sdk_option(jui_basic_slider_label, 1, sdk_option_label)));
}

static void packages_build_text_to_draw_and_write(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    put_text("half");
    CHECK(test, sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0) != 0);
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, level_is("half"));
    uint32_t refused = engine.frame.refused;
    for (uint32_t i = 0; i < too_many; i++) {
        uint32_t used = sdk_scratch_put('x');
        (void)used;
    }
    CHECK_EQ_U64(test, engine.frame.reads.scratch_used, jui_scratch_bytes);
    CHECK(test, engine.frame.refused > refused);
    CHECK_EQ_U64(test, sdk_scratch_put(UINT8_MAX + 1), 0);
}

static void packages_write_a_row_field(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    kit_text(&engine, slot_hidden, "text", "label");
    jui_frame_enter(&engine);
    sdk_row_key(text, jui_basic_text_text);
    put_text("Green");
    sdk_write_text(node, sdk_row_field(node, jui_basic_slider_label, 1), sdk_ref_scratch);
    CHECK(test, text_at("/options/1/label", "Green"));
    CHECK(test, text_at("/options/0/label", "Red"));
}

static void local_texts_belong_to_their_node(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t slider = kit_node_of(&engine, slot_slider);
    uint32_t hidden = kit_node_of(&engine, slot_hidden);
    uint32_t root = kit_node_of(&engine, slot_root);
    put_text("abc");
    sdk_write_text(slider, sdk_ref_local, sdk_ref_scratch);
    put_text("de");
    sdk_write_text(hidden, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(slider, sdk_ref_local), 3);
    CHECK_EQ_U64(test, sdk_text_byte(hidden, sdk_ref_local, 1), 'e');
    uint32_t refused = engine.frame.refused;
    sdk_write_text(root, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    sdk_scratch_clear();
    sdk_write_text(slider, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(slider, sdk_ref_local), 0);
    put_text("xy");
    sdk_write_text(root, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(root, sdk_ref_local), 2);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    CHECK_EQ_U64(test, sdk_text_length(hidden, sdk_ref_local), 2);
}

static void a_local_text_that_yields_makes_room(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t slider = kit_node_of(&engine, slot_slider);
    uint32_t hidden = kit_node_of(&engine, slot_hidden);
    uint32_t root = kit_node_of(&engine, slot_root);
    put_text("abc");
    sdk_write_text(slider, sdk_ref_local, sdk_ref_scratch);
    sdk_write_text(hidden, sdk_ref_local, sdk_ref_scratch);
    sdk_text_editor(slider, sdk_ref_local, sdk_editor_yields);
    sdk_text_editor(hidden, sdk_ref_local, sdk_editor_yields);
    sdk_text_editor(slider, sdk_ref_local, 0);
    sdk_write_text(root, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(slider, sdk_ref_local), 3);
    CHECK_EQ_U64(test, sdk_text_length(hidden, sdk_ref_local), 0);
    CHECK_EQ_U64(test, sdk_text_length(root, sdk_ref_local), 3);
    uint32_t refused = engine.frame.refused;
    sdk_write_text(hidden, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
}

static int folds_to(const char *text, const char *expected) {
    uint8_t bytes[64];
    uint32_t length = (uint32_t)strlen(text);
    memcpy(bytes, text, length);
    SdkTextSpan span = {bytes, length, 0};
    sdk_text_fold(kit_node_of(&engine, slot_slider), &span);
    return length == strlen(expected) && memcmp(bytes, expected, length) == 0;
}

static void capitals_fold_in_place(ctest_t *test) {
    kit_slider_screen(&engine);
    CHECK(test, folds_to("Flat WHITE [@Z`{]", "flat white [@z`{]"));
    CHECK(test, folds_to("АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЬЮЯ", "абвгдежзийклмнопрстуфхцчшщъьюя"));
    CHECK(test, folds_to("абвгдежзийклмнопрстуфхцчшщъьюя", "абвгдежзийклмнопрстуфхцчшщъьюя"));
    CHECK(test, folds_to("ЁЂЃЄІЇЏ Ґ Ғ Ә Ө Ӂ Ӏ Ӝ", "ёђѓєіїџ ґ ғ ә ө ӂ ӏ ӝ"));
    CHECK(test, folds_to("ÀÖØÞ×÷ßÿ", "àöøþ×÷ßÿ"));
    CHECK(test, folds_to("ĀĄĆČĐĞ Ĺň Ň ŁŐŘŠŽ ŹŻ źżž", "āąćčđğ ĺň ň łőřšž źż źżž"));
    CHECK(test, folds_to("ΆΈΉΊΌΎΏ ΑΡΣΤΩ ς", "άέήίόύώ αρστω σ"));
}

static void what_has_no_capital_stays_as_it_is(ctest_t *test) {
    kit_slider_screen(&engine);
    CHECK(test, folds_to("5 € カ 😀", "5 € カ 😀"));
    CHECK(test, folds_to("\xC3", "\xC3"));
    CHECK(test, folds_to("\xC1\x81" "A\x90", "\xC1\xA1" "a\x90"));
}

static void fill_distinct_text(char *out, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        out[i] = (char)('!' + i);
    }
    out[length] = 0;
}

static uint32_t read_span_evals(uint32_t node, SdkTextSpan span, uint32_t *length_out) {
    uint32_t before = engine.frame.text_evals;
    *length_out = sdk_text_copy(node, jui_basic_text_text, &span);
    return engine.frame.text_evals - before;
}

static void check_partial_offset_read(ctest_t *test, uint32_t text, const char *sample) {
    uint8_t chunk[16];
    uint32_t length = 0;
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){chunk, sizeof chunk, 13}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(chunk, sample + 13, sizeof chunk), 0);
    memset(chunk, 0x5a, sizeof chunk);
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){chunk, sizeof chunk, 55}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(chunk, sample + 55, 9), 0);
    for (uint32_t i = 9; i < sizeof chunk; i++) {
        CHECK_EQ_U64(test, chunk[i], 0x5a);
    }
}

static void text_copy_reads_distinct_bytes_at_offsets(ctest_t *test) {
    char sample[65];
    fill_distinct_text(sample, 64);
    kit_slider_screen(&engine);
    kit_text(&engine, slot_hidden, "text", sample);
    jui_frame_enter(&engine);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    uint8_t full[64];
    uint32_t length = 0;
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){full, sizeof full, 0}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(full, sample, sizeof full), 0);
    check_partial_offset_read(test, text, sample);
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){0, 0, 0}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
}

static void range_inside_accepts_inside_and_zero_length(ctest_t *test) {
    JuiRange window = {1000, 2000};
    CHECK(test, jui_frame_range_inside(window, 1000, 1000));
    CHECK(test, jui_frame_range_inside(window, 1200, 64));
    CHECK(test, jui_frame_range_inside(window, 1000, 0));
    CHECK(test, jui_frame_range_inside(window, 2000, 0));
}

static void range_inside_rejects_outside_and_overflow(ctest_t *test) {
    JuiRange window = {1000, 2000};
    CHECK(test, !jui_frame_range_inside(window, 1950, 51));
    CHECK(test, !jui_frame_range_inside(window, 999, 2));
    CHECK(test, !jui_frame_range_inside(window, UINTPTR_MAX - 8, 16));
    CHECK(test, !jui_frame_range_inside(window, 1500, UINTPTR_MAX));
    CHECK(test, !jui_frame_range_inside(window, 999, 0));
    CHECK(test, !jui_frame_range_inside(window, 2001, 0));
}

typedef struct {
    uint8_t before[16];
    SdkTextSpan span;
    uint8_t buffer[16];
    uint8_t after[16];
} WindowArena;

static void check_window_refusal(ctest_t *test, uint32_t text, WindowArena *arena, SdkTextSpan *span) {
    memset(arena->before, 0x5a, sizeof arena->before);
    memset(arena->buffer, 0x5a, sizeof arena->buffer);
    memset(arena->after, 0x5a, sizeof arena->after);
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, span), 0);
    for (uint32_t i = 0; i < sizeof arena->before; i++) {
        CHECK_EQ_U64(test, arena->before[i], 0x5a);
        CHECK_EQ_U64(test, arena->buffer[i], 0x5a);
        CHECK_EQ_U64(test, arena->after[i], 0x5a);
    }
}

static void check_all_window_refusals(ctest_t *test, uint32_t text, WindowArena *arena) {
    SdkTextSpan outside_span = {arena->buffer, sizeof arena->buffer, 0};
    arena->span = (SdkTextSpan){arena->buffer, sizeof arena->buffer + 1, 0};
    check_window_refusal(test, text, arena, &arena->span);
    arena->span = (SdkTextSpan){arena->buffer, UINT32_MAX, 0};
    check_window_refusal(test, text, arena, &arena->span);
    arena->span = (SdkTextSpan){arena->before, sizeof arena->before, 0};
    check_window_refusal(test, text, arena, &arena->span);
    check_window_refusal(test, text, arena, &outside_span);
}

static void text_copy_enforces_package_window(ctest_t *test) {
    static const char sample[] = "0123456789abcdef";
    static const SdkPackage package = {0};
    WindowArena arena;
    kit_slider_screen(&engine);
    kit_text(&engine, slot_hidden, "text", sample);
    jui_frame_enter(&engine);
    engine.packages[0] = &package;
    engine.call_package = &package;
    jui_frame_package_window(&engine, &package, (uintptr_t)&arena.span, (uintptr_t)arena.after);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    check_all_window_refusals(test, text, &arena);
    arena.span = (SdkTextSpan){arena.buffer, sizeof arena.buffer, 0};
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, &arena.span), 16);
    CHECK_EQ_U64(test, memcmp(arena.buffer, sample, sizeof arena.buffer), 0);
    arena.span = (SdkTextSpan){0, 0, 0};
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, &arena.span), 16);
    jui_frame_package_windows_clear();
}

static void a_heading_is_read_once_and_never_out_of_date(ctest_t *test) {
    kit_slider_screen(&engine);
    kit_bound(&engine, slot_hidden, "text", "/word");
    kit_data_text(&engine, "/word", "## Tonight");
    jui_frame_enter(&engine);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    uint32_t words = sdk_option(jui_basic_text_text, 0, sdk_option_heading);
    uint32_t before = engine.frame.text_evals;
    CHECK_EQ_U64(test, sdk_heading(text, jui_basic_text_text), 2);
    CHECK_EQ_U64(test, sdk_text_length(text, words), 7);
    CHECK_EQ_U64(test, sdk_text_byte(text, words, 0), 'T');
    CHECK_EQ_U64(test, engine.frame.text_evals - before, 1);
    CHECK_EQ_U64(test, sdk_text_length(text, jui_basic_text_text), 10);
    CHECK_EQ_U64(test, sdk_text_length(text, words), 7);
    kit_data_text(&engine, "/word", "#1 table");
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_heading(text, jui_basic_text_text), 0);
    CHECK_EQ_U64(test, sdk_text_length(text, words), 8);
}

static void a_quiet_write_stays_out_of_undo_history(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    put_text("first");
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, level_is("first"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_undo);
    put_text("second");
    sdk_history_quiet(node);
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, level_is("second"));
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK(test, !level_is("first") && !level_is("second"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_redo);
    put_text("quiet");
    sdk_history_quiet(node);
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, level_is("quiet"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_redo);
}

static void a_quiet_flag_clears_without_writing_the_model(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    engine.input_cause = 1;
    put_text("kept");
    sdk_history_quiet(node);
    sdk_write_text(node, sdk_ref_local, sdk_ref_scratch);
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_undo);
    engine.input_cause = 2;
    sdk_history_quiet(node);
    sdk_write_text(text, jui_basic_text_text, sdk_ref_scratch);
    put_text("after");
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK(test, level_is("kept"));
    engine.input_cause = 3;
    JuiEngine *outer = jui_frame_call_open(&engine);
    sdk_history_quiet(node);
    jui_frame_call_close(outer);
    jui_frame_enter(&engine);
    put_text("later");
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK(test, level_is("kept"));
}

static void fill_the_store_up_to(uint32_t smallest) {
    static uint8_t filler[512];
    uint32_t index = 0;
    for (uint32_t size = sizeof filler; size >= smallest; size /= 2) {
        JuiScalar scalar = {jui_kind_string, false, {0, 0}, {filler, size}};
        JuiDataStatus status = jui_data_ok;
        while (status == jui_data_ok) {
            char place[] = "/fill/000";
            place[6] = (char)('0' + index / 100);
            place[7] = (char)('0' + index / 10 % 10);
            place[8] = (char)('0' + index % 10);
            status = jui_data_put(&engine.data, kit_surface, (JuiBytes){(const uint8_t *)place, sizeof place - 1}, &scalar);
            index++;
        }
    }
}

static void a_refused_write_keeps_the_undo_steps(ctest_t *test) {
    char large[257];
    memset(large, 'x', sizeof large - 1);
    large[sizeof large - 1] = 0;
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    const char *const texts[] = {"first", "second", large};
    for (uint32_t i = 0; i < 3; i++) {
        engine.input_cause = i + 1;
        put_text(texts[i]);
        sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
        CHECK(test, level_is(texts[i < 2 ? i : 1]));
        CHECK_EQ_U64(test, engine.frame.refused, i / 2);
        if (i == 1) {
            fill_the_store_up_to(64);
        }
    }
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_undo);
    CHECK(test, jui_frame_undo(&engine, kit_surface) && level_is("second"));
    CHECK(test, jui_frame_undo(&engine, kit_surface) && level_is("first"));
}

CTEST_SUITE("sdk",
           { "text_copy_reads_distinct_bytes_at_offsets", text_copy_reads_distinct_bytes_at_offsets },
           { "range_inside_accepts_inside_and_zero_length", range_inside_accepts_inside_and_zero_length },
           { "range_inside_rejects_outside_and_overflow", range_inside_rejects_outside_and_overflow },
           { "text_copy_enforces_package_window", text_copy_enforces_package_window },
           { "packages_read_bytes_and_row_fields", packages_read_bytes_and_row_fields },
           { "packages_build_text_to_draw_and_write", packages_build_text_to_draw_and_write },
           { "packages_write_a_row_field", packages_write_a_row_field },
           { "local_texts_belong_to_their_node", local_texts_belong_to_their_node },
           { "a_local_text_that_yields_makes_room", a_local_text_that_yields_makes_room },
           { "capitals_fold_in_place", capitals_fold_in_place },
           { "what_has_no_capital_stays_as_it_is", what_has_no_capital_stays_as_it_is },
           { "a_heading_is_read_once_and_never_out_of_date", a_heading_is_read_once_and_never_out_of_date },
           { "a_quiet_write_stays_out_of_undo_history", a_quiet_write_stays_out_of_undo_history },
           { "a_quiet_flag_clears_without_writing_the_model", a_quiet_flag_clears_without_writing_the_model },
           { "a_refused_write_keeps_the_undo_steps", a_refused_write_keeps_the_undo_steps })
