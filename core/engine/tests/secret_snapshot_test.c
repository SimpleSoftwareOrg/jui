#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_name,
    slot_secret,
    slot_send,
    slot_label,
    slot_note,
    record_bytes = 256,
    inside = 10,
    piece = 3
};

static const char marker[] = "Zq7marker";
static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static _Alignas(records_align) uint8_t buffer[record_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;

static void field(JuiEngine *target, uint32_t slot, const char *name, const char *path) {
    kit_component(target, slot, name, "TextField");
    kit_bound(target, slot, "value", path);
}

static void screen(JuiEngine *target, const char *variant) {
    static const uint32_t parts[] = {slot_name, slot_secret, slot_send};
    jui_engine_init(target);
    kit_create(target);
    field(target, slot_name, "name", "/form/name");
    field(target, slot_secret, "secret", "/form/secret");
    kit_text(target, slot_secret, "variant", variant);
    kit_component(target, slot_send, "send", "Button");
    kit_child_at(target, slot_send, "child", slot_label);
    kit_action(target, slot_send, "send", "/form/secret");
    kit_component(target, slot_label, "label", "Text");
    kit_text(target, slot_label, "text", "Send");
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, parts, 3);
    kit_viewport(target, 300, 300);
}

static void frame(void) {
    jui_snapshot_frame(&engine, &replay);
}

static void click(uint32_t slot) {
    uint32_t node = jui_frame_find(&engine.frame, jui_component_row(&engine.tables, slot), jui_row_none);
    kit_click(&engine, sdk_left(engine.frame.point[node]) + inside, sdk_top(engine.frame.point[node]) + inside);
}

static void open_page(const char *variant, uint32_t focused) {
    screen(&engine, variant);
    jui_replay_init(&replay, 1);
    replay.boundaries = jui_replay_boundary_surface;
    frame();
    click(focused);
    frame();
}

static void take(void) {
    JuiBytes record = {buffer, records_writer_finish(&writer)};
    JuiApplyStatus status = jui_snapshot_record(&engine, &replay, record);
    (void)status;
}

static void type(const char *bytes) {
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsText *text = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, (const uint8_t *)bytes, (uint32_t)strlen(bytes));
    take();
}

static void press(uint32_t code, uint32_t modifiers) {
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, RECORDS_NONE);
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    take();
}

static bool holds(JuiBytes bytes, const char *word, uint32_t length) {
    for (uint32_t i = 0; i + length <= bytes.length; i++) {
        if (memcmp(bytes.bytes + i, word, length) == 0) {
            return true;
        }
    }
    return false;
}

static JuiBytes ring(void) {
    return (JuiBytes){log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
}

static bool told(JuiBytes bytes) {
    bool found = false;
    for (uint32_t i = 0; i + piece < sizeof marker; i++) {
        found = found || holds(bytes, marker + i, piece);
    }
    return found;
}

static JuiBytes snapshot(void) {
    bool written = jui_snapshot_write(&engine, &replay);
    (void)written;
    return ring();
}

static bool sends(const char *text) {
    jui_engine_outbox_clear(&engine);
    click(slot_send);
    JuiBytes outbox = jui_engine_outbox(&engine);
    return outbox.length > 0 && holds(outbox, text, (uint32_t)strlen(text));
}

static JuiBytes value_in(const JuiEngine *target) {
    const JuiData *data = &target->data;
    return jui_data_text(data, jui_data_find(data, jui_data_root(data, 0), jui_bytes_of("/form/secret")));
}

static bool restore(const char *variant) {
    JuiBytes log = snapshot();
    static JuiSnapshotState state;
    uint32_t offset = 0;
    JuiReplayEntry entry;
    bool good = jui_snapshot_find(log, &offset, &state) == jui_snapshot_ok;
    screen(&twin, variant);
    while (good && jui_replay_next(log, &offset, &entry)) {
        good = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    return good;
}

static void what_is_typed_pasted_and_edited_is_sent_and_never_logged(ctest_t *test) {
    open_page("obscured", slot_secret);
    type("Z");
    type("q7marker!");
    press(records_key_named_base + records_named_backspace, 0);
    CHECK(test, !told(snapshot()));
    frame();
    CHECK(test, sends(marker));
    frame();
    CHECK(test, sends(marker));
    CHECK(test, !told(snapshot()) && holds(ring(), "xxxxxxxxx", 9));
    CHECK_EQ_U64(test, replay.header.dropped, 0);
}

static void a_replay_has_as_many_dots_and_the_caret_in_its_place(ctest_t *test) {
    open_page("obscured", slot_secret);
    type("Z\xd0\x9f\xe2\x82\xac\xf0\x9f\x94\x91marker");
    press(records_key_named_base + records_named_arrow_left, 0);
    frame();
    CHECK(test, restore("obscured"));
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
    CHECK_EQ_U64(test, twin.focus.caret, engine.focus.caret);
    CHECK_EQ_U64(test, value_in(&twin).length, value_in(&engine).length);
    CHECK_EQ_U64(test, jui_bytes_points(value_in(&twin)), jui_bytes_points(value_in(&engine)));
    CHECK(test, !holds(value_in(&twin), "mar", piece) && holds(value_in(&engine), "marker", 6));
}

static void a_field_that_is_obscured_later_takes_its_letters_out_of_the_ring(ctest_t *test) {
    open_page("shortText", slot_secret);
    type(marker);
    frame();
    CHECK(test, told(snapshot()));
    kit_text(&engine, slot_secret, "variant", "obscured");
    replay.boundaries = jui_replay_boundary_surface;
    frame();
    CHECK(test, !told(ring()));
    frame();
    CHECK(test, !told(ring()) && !told(snapshot()));
    CHECK(test, restore("obscured") && sends(marker));
}

static void letters_erased_before_the_field_is_obscured_go_too(ctest_t *test) {
    open_page("shortText", slot_secret);
    type(marker);
    press('a', records_modifier_control);
    press(records_key_named_base + records_named_backspace, 0);
    frame();
    CHECK(test, told(ring()));
    kit_text(&engine, slot_secret, "variant", "obscured");
    frame();
    CHECK(test, !told(ring()) && !told(snapshot()));
}

static void a_field_that_shows_its_letters_again_stays_a_secret(ctest_t *test) {
    open_page("obscured", slot_secret);
    type("Zq7");
    frame();
    kit_text(&engine, slot_secret, "variant", "shortText");
    frame();
    type("marker");
    frame();
    CHECK(test, !told(ring()) && !told(snapshot()));
    CHECK(test, engine.history.count > 0 && sends(marker));
    CHECK_EQ_U64(test, replay.header.dropped, 0);
}

static void an_answer_of_the_agent_keeps_the_secret_and_the_ring(ctest_t *test) {
    open_page("obscured", slot_secret);
    type("Zq7");
    kit_data_text(&engine, "/form/secret", marker);
    replay.boundaries = jui_replay_boundary_surface;
    frame();
    CHECK(test, !told(ring()));
    CHECK_EQ_U64(test, replay.header.dropped, 0);
    kit_data_delete(&engine, "/form");
    kit_data_text(&engine, "/form/secret", marker);
    replay.boundaries = jui_replay_boundary_surface;
    frame();
    CHECK(test, !told(ring()) && !told(snapshot()));
}

static void an_obscured_field_bound_to_another_value(ctest_t *test, bool boundary, const char *next) {
    open_page("obscured", slot_name);
    type(marker);
    frame();
    click(slot_secret);
    frame();
    CHECK(test, told(snapshot()));
    kit_bound(&engine, slot_secret, "value", "/form/name");
    replay.boundaries = boundary ? jui_replay_boundary_surface : 0;
    type(next);
    frame();
    CHECK(test, !told(ring()));
    CHECK(test, !told(snapshot()));
}

static void a_field_bound_to_a_value_that_was_shown_takes_it_out_of_the_ring(ctest_t *test) {
    an_obscured_field_bound_to_another_value(test, true, "8");
    an_obscured_field_bound_to_another_value(test, false, "8");
}

static void a_value_that_was_there_before_the_first_frame_leaves_no_snapshot(ctest_t *test) {
    screen(&engine, "obscured");
    kit_data_text(&engine, "/form/secret", marker);
    jui_replay_init(&replay, 1);
    replay.boundaries = jui_replay_boundary_surface;
    CHECK(test, jui_replay_note_packages(&replay, 0));
    frame();
    CHECK(test, !told(ring()));
    CHECK_EQ_U64(test, replay.header.entries, 2);
    CHECK_EQ_U64(test, replay.header.dropped, 0);
    replay.boundaries = jui_replay_boundary_surface;
    frame();
    CHECK(test, !told(ring()) && holds(ring(), "xxxxxxxxx", 9));
    CHECK(test, restore("obscured") && sends(marker));
}

static void another_field_is_logged_as_it_is(ctest_t *test) {
    open_page("obscured", slot_name);
    type("Ada");
    frame();
    click(slot_secret);
    type(marker);
    frame();
    JuiBytes log = snapshot();
    CHECK(test, holds(log, "Ada", piece) && !told(log));
    CHECK_EQ_U64(test, replay.header.dropped, 0);
    CHECK(test, restore("obscured"));
    CHECK_EQ_U64(test, twin.history.count, engine.history.count);
}

static JuiBytes check_program(void) {
    static uint8_t bytes[record_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"word", 4);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)"/form/secret", 12);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    records_program_text(&program_writer, records_op_call, (const uint8_t *)"strength", 8);
    records_program_resolve(&program_writer, 0, RECORDS_NONE);
    return (JuiBytes){bytes, records_program_finish(&program_writer, bytes, sizeof bytes)};
}

static void an_agent_function_that_gets_the_value_is_not_logged_with_it(ctest_t *test) {
    open_page("obscured", slot_secret);
    kit_component(&engine, slot_note, "note", "Text");
    kit_program(&engine, slot_note, "text", check_program());
    static const uint32_t parts[] = {slot_secret, slot_note};
    kit_children(&engine, slot_root, parts, 2);
    type(marker);
    jui_engine_outbox_clear(&engine);
    frame();
    CHECK(test, told(jui_engine_outbox(&engine)));
    CHECK(test, !told(snapshot()));
}

static void no_hash_of_a_secret_is_in_the_state(ctest_t *test) {
    open_page("obscured", slot_secret);
    type(marker);
    frame();
    engine.focus.cut_text = jui_bytes_hash(value_in(&engine));
    static JuiSnapshotState state;
    uint32_t offset = 0;
    CHECK_EQ_U64(test, jui_snapshot_find(snapshot(), &offset, &state), jui_snapshot_ok);
    CHECK_EQ_U64(test, state.focus.cut_text, 0);
    CHECK_EQ_U64(test, state.focus.caret, engine.focus.caret);
}

CTEST_SUITE("secret_snapshot",
            { "what_is_typed_pasted_and_edited_is_sent_and_never_logged", what_is_typed_pasted_and_edited_is_sent_and_never_logged },
            { "a_replay_has_as_many_dots_and_the_caret_in_its_place", a_replay_has_as_many_dots_and_the_caret_in_its_place },
            { "a_field_that_is_obscured_later_takes_its_letters_out_of_the_ring", a_field_that_is_obscured_later_takes_its_letters_out_of_the_ring },
            { "letters_erased_before_the_field_is_obscured_go_too", letters_erased_before_the_field_is_obscured_go_too },
            { "a_field_that_shows_its_letters_again_stays_a_secret", a_field_that_shows_its_letters_again_stays_a_secret },
            { "an_answer_of_the_agent_keeps_the_secret_and_the_ring", an_answer_of_the_agent_keeps_the_secret_and_the_ring },
            { "a_value_that_was_there_before_the_first_frame_leaves_no_snapshot", a_value_that_was_there_before_the_first_frame_leaves_no_snapshot },
            { "a_field_bound_to_a_value_that_was_shown_takes_it_out_of_the_ring", a_field_bound_to_a_value_that_was_shown_takes_it_out_of_the_ring },
            { "another_field_is_logged_as_it_is", another_field_is_logged_as_it_is },
            { "an_agent_function_that_gets_the_value_is_not_logged_with_it", an_agent_function_that_gets_the_value_is_not_logged_with_it },
            { "no_hash_of_a_secret_is_in_the_state", no_hash_of_a_secret_is_in_the_state })
