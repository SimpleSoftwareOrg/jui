#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_name,
    slot_secret,
    at_sign = '@',
    record_bytes = 256,
    halfway = 10
};

static JuiEngine engine;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static _Alignas(records_align) uint8_t buffer[record_bytes];
static RecordsWriter writer;

static void field(uint32_t slot, const char *name, const char *variant, const char *path) {
    kit_component(&engine, slot, name, "TextField");
    kit_text(&engine, slot, "variant", variant);
    kit_bound(&engine, slot, "value", path);
}

static void frame(void) {
    jui_snapshot_frame(&engine, &replay);
}

static void start(uint32_t focused) {
    static const uint32_t fields[] = {slot_name, slot_secret};
    jui_engine_init(&engine);
    kit_create(&engine);
    field(slot_name, "name", "shortText", "/name");
    field(slot_secret, "secret", "obscured", "/secret");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, fields, 2);
    kit_viewport(&engine, 300, 300);
    jui_engine_frame(&engine);
    kit_click(&engine, halfway * 2, focused == slot_name ? halfway : sdk_top(engine.frame.point[engine.frame.nodes - 1]) + halfway);
    jui_replay_init(&replay, 1);
    frame();
}

static void take(void) {
    JuiBytes record = {buffer, records_writer_finish(&writer)};
    JuiApplyStatus status = jui_snapshot_record(&engine, &replay, record);
    (void)status;
}

static void type(uint32_t phase, const char *bytes) {
    uint32_t length = (uint32_t)strlen(bytes);
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsText *text = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    text->phase = phase;
    text->cursor_start = phase == records_text_preedit ? length : 0;
    text->cursor_end = text->cursor_start;
    text->text = records_writer_tail(&writer, (const uint8_t *)bytes, length);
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

static bool inputs_hold(const char *letters) {
    size_t length = strlen(letters);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry;
    while (jui_replay_next(log, &offset, &entry)) {
        for (uint32_t i = 0; entry.kind == jui_replay_input && i + length <= entry.bytes.length; i++) {
            if (memcmp(entry.bytes.bytes + i, letters, length) == 0) {
                return true;
            }
        }
    }
    return false;
}

static RecordsKey last_key(void) {
    RecordsKey key;
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    memcpy(&key, log.bytes + log.length - sizeof key, sizeof key);
    return key;
}

static bool last_frame_after_secret(void) {
    JuiReplayFrame drawn;
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    memcpy(&drawn, log.bytes + log.length - sizeof drawn, sizeof drawn);
    return (drawn.boundaries & jui_replay_after_secret) != 0;
}

static JuiBytes stored(const char *name) {
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)name, (uint32_t)strlen(name)});
    return jui_data_text(&engine.data, node);
}

static void what_is_typed_into_an_obscured_field_is_not_recorded(ctest_t *test) {
    start(slot_secret);
    CHECK(test, !last_frame_after_secret());
    type(records_text_commit, "Zq7marker");
    frame();
    CHECK_EQ_U64(test, stored("secret").length, 9);
    CHECK(test, !inputs_hold("Zq7") && !inputs_hold("marker"));
    CHECK(test, inputs_hold("xxxxxxxxx") && !inputs_hold("xxxxxxxxxx"));
    CHECK(test, last_frame_after_secret());
}

static void other_letters_keep_their_length(ctest_t *test) {
    start(slot_secret);
    type(records_text_commit, "\xd0\x9f\xe2\x82\xac\xf0\x9f\x94\x91");
    CHECK(test, inputs_hold("\xd3\xa0\xe3\xa0\xa0\xf3\xa0\xa0\xa0"));
    CHECK(test, !inputs_hold("\xe2\x82\xac"));
}

static void a_composition_is_not_recorded_either(ctest_t *test) {
    start(slot_secret);
    type(records_text_preedit, "nih");
    frame();
    type(records_text_commit, "nihon");
    CHECK_EQ_U64(test, stored("secret").length, 5);
    CHECK(test, !inputs_hold("nih") && inputs_hold("xxxxx"));
}

static void an_ordinary_field_is_recorded_as_it_was(ctest_t *test) {
    start(slot_name);
    type(records_text_commit, "Zq7marker");
    press('Q', records_modifier_shift);
    frame();
    CHECK_EQ_U64(test, stored("name").length, 9);
    CHECK(test, inputs_hold("Zq7marker") && !inputs_hold("xxx"));
    CHECK(test, !last_frame_after_secret());
}

static void a_letter_right_after_tab_belongs_to_the_next_field(ctest_t *test) {
    start(slot_name);
    type(records_text_commit, "Ada");
    press(records_key_named_base + records_named_tab, 0);
    type(records_text_commit, "Zq7marker");
    CHECK_EQ_U64(test, stored("secret").length, 9);
    CHECK(test, inputs_hold("Ada") && !inputs_hold("Zq7marker"));
}

static void a_key_of_a_letter_is_a_stand_in_and_a_command_stays(ctest_t *test) {
    start(slot_secret);
    press('Q', records_modifier_shift);
    CHECK_EQ_U64(test, last_key().code, 'x');
    CHECK_EQ_U64(test, last_key().modifiers, 0);
    press(at_sign, records_modifier_control | records_modifier_alt);
    CHECK_EQ_U64(test, last_key().code, 'x');
    press('v', records_modifier_control);
    CHECK_EQ_U64(test, last_key().code, 'v');
    press(records_key_named_base + records_named_backspace, 0);
    CHECK_EQ_U64(test, last_key().code, records_key_named_base + records_named_backspace);
}

static void before_the_engine_has_answered_every_letter_is_a_stand_in(ctest_t *test) {
    start(slot_name);
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsText *text = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, (const uint8_t *)"Zq7marker", 9);
    JuiBytes record = {buffer, records_writer_finish(&writer)};
    CHECK(test, jui_replay_note_veiled(&replay, record));
    CHECK(test, !inputs_hold("Zq7") && inputs_hold("xxxxxxxxx"));
    jui_replay_unveil(&replay, record);
    CHECK(test, inputs_hold("Zq7marker") && !inputs_hold("xxx"));
}

CTEST_SUITE("secret_ring",
            { "what_is_typed_into_an_obscured_field_is_not_recorded", what_is_typed_into_an_obscured_field_is_not_recorded },
            { "other_letters_keep_their_length", other_letters_keep_their_length },
            { "a_composition_is_not_recorded_either", a_composition_is_not_recorded_either },
            { "an_ordinary_field_is_recorded_as_it_was", an_ordinary_field_is_recorded_as_it_was },
            { "a_letter_right_after_tab_belongs_to_the_next_field", a_letter_right_after_tab_belongs_to_the_next_field },
            { "a_key_of_a_letter_is_a_stand_in_and_a_command_stays", a_key_of_a_letter_is_a_stand_in_and_a_command_stays },
            { "before_the_engine_has_answered_every_letter_is_a_stand_in", before_the_engine_has_answered_every_letter_is_a_stand_in })
