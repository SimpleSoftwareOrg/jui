#include <string.h>

#include "core/frame/names.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_third,
    slot_fourth,
    slot_fifth,
    room_catalog = 1,
    room_hash = 0x5eed0002,
    label = 0,
    value_slot = 1,
    both = 0,
    draws_only = 1,
    announces_only = 2,
    line_width = 3600,
    page_width = 4000,
    page_height = 2000,
    alphabet = 26,
    line_height = 20,
    deposit_bytes = 7,
    long_bytes = 200,
    long_rows = 40,
    answer_bytes = 5000,
    made_bytes = 3000,
    most_bytes = jui_frame_text_bytes - 3,
    tall = 60000,
    field_kind = 3,
    described_after_kind = 4,
    described_before_kind = 5,
    narrow_kind = 6,
    wrapped_kind = 7,
    slid_kind = 8,
    narrow = 100,
    mark_bytes = 3
};

static JuiEngine engine;
static uint32_t boxes;
static JuiDraw drawn_last;

static SdkSize line_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(line_width, line_height) : 0;
}

static void draw_line(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw(node, label, size > 0 ? point : 0, sdk_style_body | sdk_text_one_line);
}

static void announce_line(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_a11y(node, point > 0 || size > 0 ? sdk_role_text : sdk_role_group, label);
}

static void paint_both(SdkNode node, SdkPoint point, SdkSize size) {
    draw_line(node, point, size);
    announce_line(node, point, size);
}

static void paint_field(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_a11y(node, point > 0 || size > 0 ? sdk_role_textbox : sdk_role_group, label);
    sdk_a11y_state(node, 0, value_slot);
}

static void paint_described_after(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_a11y(node, point > 0 || size > 0 ? sdk_role_textbox : sdk_role_group, sdk_slot_count);
    sdk_a11y_description(node, value_slot);
}

static void paint_described_before(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_a11y_description(node, value_slot);
    sdk_a11y(node, point > 0 || size > 0 ? sdk_role_textbox : sdk_role_group, sdk_slot_count);
}

static void paint_narrow(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw_width(node, label, size > 0 ? point : 0, sdk_style_body | sdk_text_one_line | narrow << sdk_text_width_shift);
}

static SdkSize three_lines(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(line_width, 3 * line_height) : 0;
}

static void paint_wrapped(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw_width(node, label, size > 0 ? point : 0, sdk_style_body | narrow << sdk_text_width_shift);
}

static void paint_slid(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_clip(node, point, size);
    for (uint32_t i = 0; i < boxes; i++) {
        sdk_rect(point, size, sdk_box_divider);
    }
    sdk_text_draw_width(node, label, point, sdk_style_body | sdk_text_one_line | sdk_text_uncut | sdk_text_slid | narrow << sdk_text_width_shift);
    drawn_last = engine.frame.draws[engine.frame.draw_count - 1];
    sdk_rect(point, size, sdk_box_divider);
}

static const SdkComponent components[] = {{0, line_measure, paint_both, 0, 0},         {0, line_measure, draw_line, 0, 0},
                                          {0, line_measure, announce_line, 0, 0},      {0, line_measure, paint_field, 0, 0},
                                          {0, line_measure, paint_described_after, 0, 0}, {0, line_measure, paint_described_before, 0, 0},
                                          {0, line_measure, paint_narrow, 0, 0},
                                          {0, three_lines, paint_wrapped, 0, 0},
                                          {0, line_measure, paint_slid, 0, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = room_hash, .component_count = 9, .components = components};

static void start(const uint32_t *children, uint32_t count) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, page_width, page_height);
    kit_catalog(&engine, room_catalog, "https://example.org/room.json", room_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, count);
    kit_data_text(&engine, "/label", "Deposit");
    kit_data_text(&engine, "/other", "Balance");
    (void)jui_engine_register(&engine, &package);
}

static void line(uint32_t slot, uint32_t kind, const char *path) {
    kit_typed(&engine, slot, room_catalog, kind);
    kit_slot_bound(&engine, slot, label, path);
}

static JuiBytes made(const char *path) {
    static RecordsProgramWriter program;
    static uint8_t bytes[records_header_bytes * 8];
    records_program_reset(&program);
    records_program_text(&program, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    records_program_text(&program, records_op_string, (const uint8_t *)"", 0);
    records_program_emit(&program, records_op_concat, 2, 0);
    return (JuiBytes){bytes, records_program_finish(&program, bytes, sizeof bytes)};
}

static void made_line(uint32_t slot, uint32_t kind, const char *path) {
    kit_typed(&engine, slot, room_catalog, kind);
    kit_slot_program(&engine, slot, label, made(path));
}

static void field(uint32_t slot, const char *path) {
    kit_typed(&engine, slot, room_catalog, field_kind);
    kit_slot_bound(&engine, slot, label, "/label");
    kit_slot_program(&engine, slot, value_slot, made(path));
}

static void described_field(uint32_t slot, uint32_t kind, const char *path) {
    kit_typed(&engine, slot, room_catalog, kind);
    kit_slot_bound(&engine, slot, value_slot, path);
}

static const JuiA11y *entry_of(uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node) {
            return &frame->a11y[i];
        }
    }
    return 0;
}

static void three(uint32_t second, const char *path) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    start(children, 3);
    made_line(slot_first, both, "/label");
    made_line(slot_second, second, path);
    made_line(slot_third, both, "/other");
    jui_engine_frame(&engine);
}

static bool names(uint32_t slot, const char *want) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node) {
            return kit_text_is(jui_frame_name(&engine, node, frame->a11y[i].text_offset, frame->a11y[i].text_length), want);
        }
    }
    return false;
}

static bool draws(uint32_t slot, const char *want) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].kind == jui_draw_text && frame->draws[i].node == node) {
            return kit_text_is(jui_engine_draw_text(&engine, &frame->draws[i]), want);
        }
    }
    return false;
}

static void a_drawn_and_announced_text_is_kept_once(ctest_t *test) {
    three(both, "/label");
    CHECK_EQ_U64(test, engine.frame.text_used, 3 * deposit_bytes);
    CHECK(test, draws(slot_first, "Deposit") && names(slot_first, "Deposit"));
    CHECK(test, draws(slot_second, "Deposit") && names(slot_second, "Deposit"));
    CHECK(test, draws(slot_third, "Balance") && names(slot_third, "Balance"));
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void another_text_is_kept_beside_it(ctest_t *test) {
    three(announces_only, "/other");
    CHECK_EQ_U64(test, engine.frame.text_used, 2 * deposit_bytes);
    CHECK(test, names(slot_second, "Balance") && !draws(slot_second, "Balance"));
    CHECK(test, draws(slot_first, "Deposit") && names(slot_first, "Deposit"));
    three(draws_only, "/label");
    CHECK_EQ_U64(test, engine.frame.text_used, 3 * deposit_bytes);
    CHECK(test, draws(slot_second, "Deposit") && !names(slot_second, "Deposit"));
    CHECK(test, draws(slot_third, "Balance") && names(slot_third, "Balance"));
}

static void a_page_of_long_lines_fits(ctest_t *test) {
    static char text[long_bytes + 1];
    static uint32_t children[long_rows];
    for (uint32_t i = 0; i < long_rows; i++) {
        children[i] = slot_first + i;
    }
    for (uint32_t i = 0; i < long_bytes; i++) {
        text[i] = "abcdefghijklmnopqrstuvwxyz"[i % alphabet];
    }
    start(children, long_rows);
    kit_data_text(&engine, "/label", text);
    for (uint32_t i = 0; i < long_rows; i++) {
        made_line(slot_first + i, both, "/label");
    }
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.text_used, long_rows * long_bytes);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK(test, draws(slot_first + long_rows - 1, text) && names(slot_first + long_rows - 1, text));
}

static void full_store_with_two_fields(void) {
    static char text[long_bytes + 1];
    static uint32_t children[long_rows + 2];
    for (uint32_t i = 0; i < long_rows + 2; i++) {
        children[i] = slot_first + i;
    }
    for (uint32_t i = 0; i < long_bytes; i++) {
        text[i] = "abcdefghijklmnopqrstuvwxyz"[i % alphabet];
    }
    start(children, long_rows + 2);
    kit_data_text(&engine, "/label", text);
    kit_data_text(&engine, "/short", "ok");
    for (uint32_t i = 0; i < long_rows; i++) {
        made_line(slot_first + i, both, "/label");
    }
    field(slot_first + long_rows, "/label");
    field(slot_first + long_rows + 1, "/short");
    jui_engine_frame(&engine);
}

static void a_dropped_value_is_shortened(ctest_t *test) {
    full_store_with_two_fields();
    const JuiA11y *dropped = entry_of(slot_first + long_rows);
    const JuiA11y *kept = entry_of(slot_first + long_rows + 1);
    CHECK(test, dropped != 0 && dropped->value_length == 0 && (dropped->flags & sdk_a11y_shortened) != 0);
    CHECK(test, kept != 0 && kept->value_length == 2 && (kept->flags & sdk_a11y_shortened) == 0);
}

static void a_value_of_the_data_takes_no_room(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    static char text[answer_bytes + 1];
    memset(text, 'a', answer_bytes);
    start(children, 3);
    kit_data_text(&engine, "/long", text);
    for (uint32_t i = 0; i < 3; i++) {
        field(children[i], "/other");
        kit_slot_bound(&engine, children[i], value_slot, "/long");
    }
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < 3; i++) {
        const JuiA11y *entry = entry_of(children[i]);
        CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) == 0);
        CHECK(test, entry != 0 && kit_text_is(jui_frame_text(&engine.frame, entry->value_offset, entry->value_length), text));
    }
    CHECK(test, engine.frame.text_used < answer_bytes);
}

static void a_value_that_fits_again_loses_the_mark(ctest_t *test) {
    full_store_with_two_fields();
    const JuiA11y *entry = entry_of(slot_first + long_rows);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) != 0);
    kit_data_text(&engine, "/label", "ok");
    jui_engine_frame(&engine);
    entry = entry_of(slot_first + long_rows);
    CHECK(test, entry != 0 && entry->value_length == 2 && (entry->flags & sdk_a11y_shortened) == 0);
}

static void descriptions_that_do_not_fit_mark_in_either_order(ctest_t *test) {
    static char text[long_bytes + 1];
    static uint32_t children[long_rows + 2];
    for (uint32_t i = 0; i < long_rows + 2; i++) {
        children[i] = slot_first + i;
    }
    for (uint32_t i = 0; i < long_bytes; i++) {
        text[i] = "abcdefghijklmnopqrstuvwxyz"[i % alphabet];
    }
    start(children, long_rows + 2);
    kit_data_text(&engine, "/label", text);
    for (uint32_t i = 0; i < long_rows; i++) {
        made_line(slot_first + i, both, "/label");
    }
    described_field(slot_first + long_rows, described_before_kind, "/label");
    described_field(slot_first + long_rows + 1, described_after_kind, "/label");
    jui_engine_frame(&engine);
    const JuiA11y *before = entry_of(slot_first + long_rows);
    const JuiA11y *after = entry_of(slot_first + long_rows + 1);
    CHECK(test, before != 0 && (before->flags & sdk_a11y_shortened) != 0);
    CHECK(test, after != 0 && (after->flags & sdk_a11y_shortened) != 0);
}

static const JuiDraw *draw_of(uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].kind == jui_draw_text && frame->draws[i].node == node) {
            return &frame->draws[i];
        }
    }
    return 0;
}

static const char *answer(char letter) {
    static char text[answer_bytes + 1];
    memset(text, letter, answer_bytes);
    return text;
}

static void three_answers(void) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    start(children, 3);
    kit_data_text(&engine, "/first", answer('a'));
    kit_data_text(&engine, "/second", answer('b'));
    for (uint32_t i = 0; i < 3; i++) {
        kit_component(&engine, slot_first + i, "answer", "Text");
    }
    kit_bound(&engine, slot_first, "text", "/first");
    kit_bound(&engine, slot_second, "text", "/second");
    kit_text(&engine, slot_third, "text", answer('c'));
}

static void a_text_of_the_page_is_not_copied(ctest_t *test) {
    three_answers();
    jui_engine_frame(&engine);
    CHECK(test, draws(slot_first, answer('a')) && names(slot_first, answer('a')));
    CHECK(test, draws(slot_second, answer('b')) && names(slot_second, answer('b')));
    CHECK(test, draws(slot_third, answer('c')) && names(slot_third, answer('c')));
    CHECK_EQ_U64(test, engine.frame.text_used, 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void a_changed_text_in_place_is_a_new_picture(ctest_t *test) {
    static const uint32_t children[] = {slot_first};
    start(children, 1);
    line(slot_first, both, "/label");
    jui_engine_frame(&engine);
    uint64_t before = engine.frame.digest;
    kit_data_text(&engine, "/label", "Depasit");
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.digest != before);
    kit_data_text(&engine, "/other", "a much longer text that nobody sees");
    kit_data_text(&engine, "/label", "Deposit");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, before);
}

static void a_made_text_without_room_ends_in_dots(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third, slot_fourth};
    static char text[made_bytes + 1];
    memset(text, 'a', made_bytes);
    start(children, 4);
    kit_data_text(&engine, "/first", text);
    for (uint32_t i = 0; i < 4; i++) {
        kit_component(&engine, slot_first + i, "answer", "Text");
        kit_program(&engine, slot_first + i, "text", made("/first"));
    }
    jui_engine_frame(&engine);
    CHECK(test, draws(slot_first, text) && draws(slot_second, text));
    const JuiDraw *cut = draw_of(slot_third);
    JuiBytes words = cut != 0 ? jui_engine_draw_text(&engine, cut) : (JuiBytes){0, 0};
    CHECK_EQ_U64(test, words.length, jui_frame_text_bytes - 2 * made_bytes);
    CHECK(test, words.length > 3 && memcmp(words.bytes + words.length - 4, "a\xE2\x80\xA6", 4) == 0);
    CHECK(test, draws(slot_fourth, "\xE2\x80\xA6"));
    CHECK(test, names(slot_third, text) && names(slot_fourth, text));
    CHECK_EQ_U64(test, engine.frame.text_used, jui_frame_text_bytes);
}

static const char *filler(uint32_t length) {
    static char text[jui_frame_text_bytes + 1];
    memset(text, 'a', length);
    text[length] = 0;
    return text;
}

static void fill(uint32_t slot, const char *path, uint32_t length) {
    kit_component(&engine, slot, "answer", "Text");
    kit_data_text(&engine, path, filler(length));
    kit_program(&engine, slot, "text", made(path));
}

static void put_narrow(uint32_t kind) {
    static char text[made_bytes + 1];
    for (uint32_t i = 0; i < made_bytes; i += 2) {
        memcpy(text + i, "\xD0\xB1", 2);
    }
    kit_data_text(&engine, "/long", text);
    line(slot_second, kind, "/long");
}

static JuiBytes narrow_beside(uint32_t room, uint32_t kind) {
    static const uint32_t children[] = {slot_first, slot_third, slot_fifth, slot_second};
    start(children, 4);
    kit_viewport(&engine, page_width, tall);
    fill(slot_first, "/first", made_bytes);
    fill(slot_third, "/first", made_bytes);
    fill(slot_fifth, "/rest", most_bytes - 2 * made_bytes - room);
    put_narrow(kind);
    jui_engine_frame(&engine);
    const JuiDraw *cut = draw_of(slot_second);
    return cut != 0 ? jui_engine_draw_text(&engine, cut) : (JuiBytes){0, 0};
}

static bool ends_in_dots(JuiBytes words) {
    return words.length >= mark_bytes && memcmp(words.bytes + words.length - mark_bytes, "\xE2\x80\xA6", mark_bytes) == 0;
}

static bool whole_letters(JuiBytes words) {
    uint32_t end = words.length - mark_bytes;
    while (end > 0 && words.bytes[end - 1] == ' ') {
        end--;
    }
    return end % 2 == 0 && (end == 0 || words.bytes[end - 1] == 0xB1);
}

static void a_cut_text_with_room_keeps_what_fits(ctest_t *test) {
    JuiBytes words = narrow_beside(1000, narrow_kind);
    CHECK(test, ends_in_dots(words) && whole_letters(words) && words.length > 2 * mark_bytes && words.length < 2 * narrow);
    CHECK_EQ_U64(test, engine.frame.text_used, most_bytes - 1000 + words.length);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void check_little_room(ctest_t *test, uint32_t room, uint32_t kind) {
    JuiBytes words = narrow_beside(room, kind);
    const JuiDraw *cut = draw_of(slot_second);
    CHECK(test, ends_in_dots(words) && whole_letters(words) && words.length <= room + mark_bytes);
    CHECK(test, cut != 0 && cut->size == jui_host_text_size(words, cut->style, kind == narrow_kind ? 0 : narrow));
    CHECK(test, draws(slot_first, filler(made_bytes)) && draws(slot_fifth, filler(most_bytes - 2 * made_bytes - room)));
    CHECK(test, engine.frame.text_used <= jui_frame_text_bytes);
}

static void a_cut_text_without_room_leaves_the_others_whole(ctest_t *test) {
    for (uint32_t room = 0; room < 2 * mark_bytes + 2; room++) {
        check_little_room(test, room, narrow_kind);
        check_little_room(test, room, wrapped_kind);
    }
}

static void slid_after(uint32_t before) {
    const uint32_t children[] = {slot_first};
    start(children, 1);
    line(slot_first, slid_kind, "/label");
    boxes = before;
    jui_engine_frame(&engine);
}

static void a_slid_text_is_cut_by_the_clip_of_its_own_node(ctest_t *test) {
    slid_after(1);
    CHECK_EQ_U64(test, drawn_last.kind, jui_draw_text);
    CHECK_EQ_U64(test, drawn_last.clip, 1);
    CHECK_EQ_U64(test, engine.frame.draws[0].clip, 0);
    CHECK_EQ_U64(test, engine.frame.draws[2].clip, 0);
}

static void a_slid_text_without_room_leaves_the_clip_of_the_last_draw(ctest_t *test) {
    slid_after(jui_draw_cap);
    CHECK_EQ_U64(test, drawn_last.kind, jui_draw_rect);
    CHECK_EQ_U64(test, drawn_last.clip, 0);
}

CTEST_SUITE("text_room",
            { "a_drawn_and_announced_text_is_kept_once", a_drawn_and_announced_text_is_kept_once },
            { "another_text_is_kept_beside_it", another_text_is_kept_beside_it },
            { "a_page_of_long_lines_fits", a_page_of_long_lines_fits },
            { "a_dropped_value_is_shortened", a_dropped_value_is_shortened },
            { "a_value_of_the_data_takes_no_room", a_value_of_the_data_takes_no_room },
            { "a_value_that_fits_again_loses_the_mark", a_value_that_fits_again_loses_the_mark },
            { "descriptions_that_do_not_fit_mark_in_either_order", descriptions_that_do_not_fit_mark_in_either_order },
            { "a_text_of_the_page_is_not_copied", a_text_of_the_page_is_not_copied },
            { "a_changed_text_in_place_is_a_new_picture", a_changed_text_in_place_is_a_new_picture },
            { "a_made_text_without_room_ends_in_dots", a_made_text_without_room_ends_in_dots },
            { "a_cut_text_with_room_keeps_what_fits", a_cut_text_with_room_keeps_what_fits },
            { "a_cut_text_without_room_leaves_the_others_whole", a_cut_text_without_room_leaves_the_others_whole },
            { "a_slid_text_is_cut_by_the_clip_of_its_own_node", a_slid_text_is_cut_by_the_clip_of_its_own_node },
            { "a_slid_text_without_room_leaves_the_clip_of_the_last_draw", a_slid_text_without_room_leaves_the_clip_of_the_last_draw })
