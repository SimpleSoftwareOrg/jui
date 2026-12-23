#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_other,
    log_sequence = 4000,
    log_bytes = 256,
    place = 7,
    many_appends = 1000
};

static JuiEngine engine;
static _Alignas(8) uint8_t log_buffer[log_bytes];
static uint32_t append_flags;

static JuiApplyStatus append(uint32_t component, const char *lines, uint32_t length, uint32_t count) {
    RecordsWriter writer;
    records_writer_open(&writer, log_buffer, sizeof log_buffer, log_sequence);
    RecordsLogAppend *record = records_writer_start(&writer, records_kind_log_append, 0);
    record->surface = kit_surface;
    record->component = component;
    record->count = count;
    record->flags = append_flags;
    record->lines = records_writer_tail(&writer, lines, length);
    JuiBytes bytes = {log_buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    return jui_engine_apply(&engine, bytes);
}

static void screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Text");
    kit_text(&engine, slot_root, "text", "Build");
}

static void lines_reach_the_component_log(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, append(slot_root, "one\0two", sizeof "one\0two", 2), jui_apply_ok);
    const JuiLog *found = jui_log_find(&engine.logs, kit_surface, slot_root);
    CHECK_EQ_U64(test, found != 0 ? found->count : 0, 2);
    CHECK(test, kit_text_is(jui_log_line(found, 1), "two"));
}

static void a_log_needs_a_live_surface(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, append(slot_root, "one", sizeof "one", 1), jui_apply_integrity);
}

static void malformed_lines_take_no_log(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, append(slot_root, "one\0two", sizeof "one\0two", 3), jui_apply_malformed);
    CHECK(test, jui_log_find(&engine.logs, kit_surface, slot_root) == 0);
}

static void logs_past_the_cap_are_full(ctest_t *test) {
    screen();
    for (uint32_t component = 0; component < jui_log_cap; component++) {
        CHECK_EQ_U64(test, append(component, "a", sizeof "a", 1), jui_apply_ok);
    }
    CHECK_EQ_U64(test, append(jui_log_cap, "a", sizeof "a", 1), jui_apply_full);
}

static void deleting_the_surface_forgets_the_log(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, append(slot_root, "a", sizeof "a", 1), jui_apply_ok);
    CHECK_EQ_U64(test, kit_delete(&engine), jui_apply_ok);
    CHECK(test, jui_log_find(&engine.logs, kit_surface, slot_root) == 0);
    CHECK_EQ_U64(test, append(slot_other, "b", sizeof "b", 1), jui_apply_integrity);
}

static void a_log_append_is_protocol_not_input(ctest_t *test) {
    screen();
    uint32_t cause = engine.input_cause;
    CHECK_EQ_U64(test, append(slot_root, "a", sizeof "a", 1), jui_apply_ok);
    CHECK_EQ_U64(test, engine.protocol_sequence, log_sequence);
    CHECK_EQ_U64(test, engine.input_cause, cause);
}

static void the_sdk_reads_the_log(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, append(slot_root, "one\0\0three", sizeof "one\0\0three", 3), jui_apply_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t node = kit_node_of(&engine, slot_root);
    CHECK_EQ_U64(test, sdk_log_count(node), 3);
    CHECK_EQ_U64(test, sdk_log_dropped(node), 0);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, 0)), 3);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, 1)), 0);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, 2)), 5);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, 3)), 0);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, UINT32_MAX)), 0);
    CHECK(test, sdk_text_hash(node, sdk_log_line(node, 0)) != sdk_text_hash(node, sdk_log_line(node, 2)));
}

static uint32_t place_after(uint32_t component, uint32_t flags) {
    screen();
    uint32_t row = jui_component_row(&engine.tables, slot_root);
    jui_component_set_state(&engine.tables, row, place);
    append_flags = flags;
    JuiApplyStatus status = append(component, "a", sizeof "a", 1);
    append_flags = 0;
    return status == jui_apply_ok ? jui_component_state(&engine.tables, row) : UINT32_MAX;
}

static void a_cleared_log_starts_at_its_first_place(ctest_t *test) {
    CHECK_EQ_U64(test, place_after(slot_root, records_log_clear), 0);
    CHECK_EQ_U64(test, place_after(slot_root, 0), place);
    CHECK_EQ_U64(test, place_after(slot_other, records_log_clear), place);
}

static uint32_t item_places_after(uint32_t flags) {
    screen();
    uint32_t row = jui_component_row(&engine.tables, slot_root);
    engine.item_states.items[0] = (JuiItemState){row, 4, place};
    engine.item_states.count = 1;
    append_flags = flags;
    JuiApplyStatus status = append(slot_root, "a", sizeof "a", 1);
    append_flags = 0;
    return status == jui_apply_ok ? engine.item_states.count : UINT32_MAX;
}

static void a_cleared_log_in_an_item_starts_at_its_first_place(ctest_t *test) {
    CHECK_EQ_U64(test, item_places_after(records_log_clear), 0);
    CHECK_EQ_U64(test, item_places_after(0), 1);
}

static void a_node_without_a_log_reads_nothing(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t node = kit_node_of(&engine, slot_root);
    CHECK_EQ_U64(test, sdk_log_count(node), 0);
    CHECK_EQ_U64(test, sdk_log_dropped(node), 0);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_log_line(node, 0)), 0);
}

static uint32_t builds_for(uint32_t appends) {
    screen();
    jui_engine_frame(&engine);
    uint32_t before = engine.builds;
    for (uint32_t i = 0; i < appends; i++) {
        (void)append(slot_root, "line", sizeof "line", 1);
    }
    if (engine.builds != before) {
        return UINT32_MAX;
    }
    jui_engine_frame(&engine);
    return engine.builds - before;
}

static void appends_build_nothing_until_the_frame(ctest_t *test) {
    CHECK_EQ_U64(test, builds_for(1), 1);
    CHECK_EQ_U64(test, builds_for(many_appends), 1);
    const JuiLog *found = jui_log_find(&engine.logs, kit_surface, slot_root);
    CHECK_EQ_U64(test, jui_log_counts(found).appended, many_appends);
}

static void an_append_marks_the_component_dirty(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    uint32_t row = jui_component_row(&engine.tables, slot_root);
    CHECK(test, row != jui_row_none && !jui_component_dirty(&engine.tables, row));
    CHECK_EQ_U64(test, append(slot_root, "a", sizeof "a", 1), jui_apply_ok);
    CHECK(test, jui_component_dirty(&engine.tables, row));
    jui_engine_frame(&engine);
    CHECK(test, !jui_component_dirty(&engine.tables, row));
}

static void a_refused_append_marks_nothing(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    uint32_t row = jui_component_row(&engine.tables, slot_root);
    CHECK_EQ_U64(test, append(slot_root, "one\0two", sizeof "one\0two", 3), jui_apply_malformed);
    CHECK(test, row != jui_row_none && !jui_component_dirty(&engine.tables, row));
}

CTEST_SUITE("log", {"lines_reach_the_component_log", lines_reach_the_component_log}, {"a_log_needs_a_live_surface", a_log_needs_a_live_surface},
            {"malformed_lines_take_no_log", malformed_lines_take_no_log}, {"logs_past_the_cap_are_full", logs_past_the_cap_are_full},
            {"deleting_the_surface_forgets_the_log", deleting_the_surface_forgets_the_log},
            {"a_log_append_is_protocol_not_input", a_log_append_is_protocol_not_input}, {"the_sdk_reads_the_log", the_sdk_reads_the_log},
            {"a_cleared_log_starts_at_its_first_place", a_cleared_log_starts_at_its_first_place},
            {"a_cleared_log_in_an_item_starts_at_its_first_place", a_cleared_log_in_an_item_starts_at_its_first_place},
            {"a_node_without_a_log_reads_nothing", a_node_without_a_log_reads_nothing},
            {"appends_build_nothing_until_the_frame", appends_build_nothing_until_the_frame},
            {"an_append_marks_the_component_dirty", an_append_marks_the_component_dirty},
            {"a_refused_append_marks_nothing", a_refused_append_marks_nothing})
