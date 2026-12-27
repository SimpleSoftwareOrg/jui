#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, answer_sequence = 4000, answer_bytes = 64 };

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static _Alignas(8) uint8_t answer_buffer[answer_bytes];

static JuiApplyStatus answer(uint32_t input) {
    RecordsWriter writer;
    records_writer_open(&writer, answer_buffer, sizeof answer_buffer, answer_sequence);
    RecordsAnswered *record = records_writer_start(&writer, records_kind_answered, 0);
    record->input = input;
    JuiBytes bytes = {answer_buffer, records_writer_finish(&writer)};
    return jui_engine_apply(&engine, bytes);
}

static void screen(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, 400, 300);
    kit_component(target, slot_root, "root", "Text");
    kit_text(target, slot_root, "text", "Pay");
    jui_engine_frame(target);
}

static void the_newest_answered_press_is_kept(ctest_t *test) {
    static const uint32_t inputs[] = {7, 9, 8, 9};
    static const uint32_t newest[] = {7, 9, 9, 9};
    screen(&engine);
    CHECK_EQ_U64(test, jui_engine_answered(&engine), 0);
    for (uint32_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        CHECK_EQ_U64(test, answer(inputs[i]), jui_apply_ok);
        CHECK_EQ_U64(test, jui_engine_answered(&engine), newest[i]);
    }
}

static void a_number_past_the_highest_is_newer(ctest_t *test) {
    screen(&engine);
    CHECK_EQ_U64(test, answer(UINT32_MAX), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_answered(&engine), UINT32_MAX);
    CHECK_EQ_U64(test, answer(3), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_answered(&engine), 3);
}

static void an_answer_is_protocol_and_draws_nothing(ctest_t *test) {
    screen(&engine);
    uint32_t cause = engine.input_cause;
    uint64_t content = engine.content_revision;
    CHECK(test, !engine.tree_unsettled && !jui_engine_due(&engine));
    CHECK_EQ_U64(test, answer(7), jui_apply_ok);
    CHECK_EQ_U64(test, engine.protocol_sequence, answer_sequence);
    CHECK_EQ_U64(test, engine.input_cause, cause);
    CHECK_EQ_U64(test, engine.content_revision, content);
    CHECK(test, !engine.tree_unsettled && !jui_engine_due(&engine));
}

static void a_new_engine_knows_no_answer(ctest_t *test) {
    screen(&engine);
    CHECK_EQ_U64(test, answer(7), jui_apply_ok);
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, jui_engine_answered(&engine), 0);
}

static void a_restored_page_keeps_the_answer(ctest_t *test) {
    screen(&engine);
    screen(&twin);
    CHECK_EQ_U64(test, answer(7), jui_apply_ok);
    jui_replay_init(&replay, 1);
    CHECK(test, jui_snapshot_write(&engine, &replay));
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && entry.kind != jui_replay_state) {
        more = jui_replay_next(log, &offset, &entry);
    }
    CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_ok);
    CHECK_EQ_U64(test, jui_engine_answered(&twin), 7);
}

CTEST_SUITE("answered",
            {"the_newest_answered_press_is_kept", the_newest_answered_press_is_kept},
            {"a_number_past_the_highest_is_newer", a_number_past_the_highest_is_newer},
            {"an_answer_is_protocol_and_draws_nothing", an_answer_is_protocol_and_draws_nothing},
            {"a_new_engine_knows_no_answer", a_new_engine_knows_no_answer},
            {"a_restored_page_keeps_the_answer", a_restored_page_keeps_the_answer})
