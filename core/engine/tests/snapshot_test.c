#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "core/host/host.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme.h"

enum {
    slot_root,
    slot_list,
    slot_item,
    slot_note,
    slot_weird,
    marker_side = 80,
    marker_hash = 0x3a7c
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static char path[48];
static RecordsProgramWriter program_writer;
static uint8_t greeting_bytes[256];
static _Alignas(8) uint8_t answer_bytes[512];

static void agent_messages(JuiEngine *target) {
    static const uint32_t root[] = {slot_note, slot_list};
    jui_engine_init(target);
    kit_create(target);
    kit_component(target, slot_note, "note", "TextField");
    kit_bound(target, slot_note, "value", "/form/note");
    kit_component(target, slot_list, "list", "List");
    kit_template(target, slot_list, slot_item, "/items");
    kit_component(target, slot_item, "item", "Text");
    kit_bound(target, slot_item, "text", "name");
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, root, 2);
    kit_data_container(target, "/items", records_value_array);
    for (uint32_t i = 0; i < 40; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(target, path, "Item");
    }
    kit_data_text(target, "/a~1b/c~0d", "escaped");
    kit_data_number(target, "/form/amount", 12.25);
    kit_data_length(target, "/rows", 5000);
    kit_data_text(target, "/rows/4000/name", "far");
}

static void user_session(void) {
    agent_messages(&engine);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 10);
    kit_type(&engine, "hello");
    kit_scroll(&engine, 20, 150, 90);
    jui_engine_frame(&engine);
}

static JuiBytes snapshot_log(void) {
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    return log;
}

static bool log_holds(JuiBytes log, const char *word) {
    uint32_t length = (uint32_t)strlen(word);
    for (uint32_t i = 0; i + length <= log.length; i++) {
        if (memcmp(log.bytes + i, word, length) == 0) {
            return true;
        }
    }
    return false;
}

static void select_all_and_erase(void) {
    kit_key(&engine, 'a', records_modifier_control);
    kit_key(&engine, records_key_named_base + 1, 0);
    jui_engine_frame(&engine);
}

static void secret_session(const char *variant) {
    agent_messages(&engine);
    kit_text(&engine, slot_note, "variant", variant);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 10);
    kit_type(&engine, "hunter");
    jui_engine_frame(&engine);
}

static void an_erased_secret_is_not_in_a_snapshot(ctest_t *test) {
    secret_session("shortText");
    select_all_and_erase();
    CHECK(test, log_holds(snapshot_log(), "hunter"));
    secret_session("obscured");
    CHECK(test, !log_holds(snapshot_log(), "hunter") && log_holds(snapshot_log(), "xxxxxx"));
    select_all_and_erase();
    CHECK(test, !log_holds(snapshot_log(), "hunter"));
    CHECK_EQ_U64(test, engine.history.count, 0);
}

static void hiding_a_field_forgets_what_was_typed_while_it_showed(ctest_t *test) {
    secret_session("shortText");
    kit_text(&engine, slot_note, "variant", "obscured");
    jui_engine_frame(&engine);
    select_all_and_erase();
    CHECK(test, !log_holds(snapshot_log(), "hunter"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), 0);
}

typedef void (*Screen)(JuiEngine *target);

static bool restore_with(JuiBytes log, Screen screen) {
    uint32_t offset = 0;
    static JuiSnapshotState state;
    if (jui_snapshot_find(log, &offset, &state) != jui_snapshot_ok) {
        return false;
    }
    screen(&twin);
    JuiReplayEntry entry;
    bool applied = true;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && applied) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return applied;
}

static bool restore(JuiBytes log) {
    return restore_with(log, agent_messages);
}

static JuiBytes text_at(JuiEngine *target, const char *pointer) {
    JuiBytes where = {(const uint8_t *)pointer, (uint32_t)strlen(pointer)};
    return jui_data_text(&target->data, jui_data_find(&target->data, jui_data_root(&target->data, kit_surface), where));
}

static void restored_state_draws_the_same(ctest_t *test) {
    user_session();
    CHECK(test, kit_text_is(text_at(&engine, "/form/note"), "hello"));
    CHECK(test, restore(snapshot_log()));
    CHECK(test, kit_text_is(text_at(&twin, "/form/note"), "hello"));
    CHECK(test, kit_text_is(text_at(&twin, "/a~1b/c~0d"), "escaped"));
    CHECK(test, kit_text_is(text_at(&twin, "/rows/4000/name"), "far"));
    CHECK_EQ_U64(test, jui_data_nodes_used(&twin.data), jui_data_nodes_used(&engine.data));
    CHECK_EQ_U64(test, twin.focus.caret, engine.focus.caret);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
    kit_type(&engine, "!");
    kit_type(&twin, "!");
    CHECK(test, kit_text_is(text_at(&twin, "/form/note"), "hello!"));
}

static void local_texts_are_restored(ctest_t *test) {
    user_session();
    uint32_t note = kit_node_of(&engine, slot_note);
    JuiLocalText *text = &engine.local_texts.texts[0];
    text->row = engine.frame.row[note];
    text->item = engine.frame.item[note];
    text->length = 5;
    memcpy(text->bytes, "draft", 5);
    engine.local_texts.count = 1;
    CHECK(test, restore(snapshot_log()));
    CHECK_EQ_U64(test, twin.local_texts.count, 1);
    CHECK_EQ_U64(test, jui_component_slot_id(&twin.tables, twin.local_texts.texts[0].row), slot_note);
    CHECK_EQ_U64(test, twin.local_texts.texts[0].item, text->item);
    CHECK(test, twin.local_texts.texts[0].length == 5 && memcmp(twin.local_texts.texts[0].bytes, "draft", 5) == 0);
}

static JuiSnapshotStatus status_with_bytes(size_t field, uint8_t fill, size_t width) {
    JuiBytes log = snapshot_log();
    static JuiSnapshotState state;
    uint32_t offset = 0;
    if (jui_snapshot_find(log, &offset, &state) != jui_snapshot_ok) {
        return jui_snapshot_layout;
    }
    agent_messages(&twin);
    JuiReplayEntry entry;
    JuiSnapshotStatus status = jui_snapshot_ok;
    while (status == jui_snapshot_ok && jui_replay_next(log, &offset, &entry)) {
        if (entry.kind == jui_replay_state) {
            memset(log_bytes + (entry.bytes.bytes - log.bytes) + field, fill, width);
        }
        status = jui_snapshot_apply(&twin, &entry);
    }
    return status;
}

static void typed_texts_that_are_cut_short_are_refused(ctest_t *test) {
    size_t count = sizeof(JuiSnapshotState) + jui_scope_cap * sizeof(JuiScope);
    user_session();
    CHECK_EQ_U64(test, status_with_bytes(count, 0, 1), jui_snapshot_ok);
    CHECK_EQ_U64(test, status_with_bytes(count, 1, 1), jui_snapshot_malformed);
    CHECK_EQ_U64(test, twin.local_texts.count, 0);
}

static void lost_start_is_not_a_snapshot(ctest_t *test) {
    static uint8_t cut[sizeof log_bytes];
    user_session();
    JuiBytes log = snapshot_log();
    uint32_t offset = 0;
    JuiReplayEntry first;
    CHECK(test, jui_replay_next(log, &offset, &first));
    memcpy(cut, log.bytes, sizeof(JuiReplayHeader));
    memcpy(cut + sizeof(JuiReplayHeader), log.bytes + offset, log.length - offset);
    JuiBytes rest = {cut, log.length - offset + (uint32_t)sizeof(JuiReplayHeader)};
    static JuiSnapshotState state;
    uint32_t found = 0;
    CHECK_EQ_U64(test, jui_snapshot_find(rest, &found, &state), jui_snapshot_malformed);
    CHECK_EQ_U64(test, jui_snapshot_find(log, &found, &state), jui_snapshot_ok);
}

static void boundaries_make_snapshots_due(ctest_t *test) {
    agent_messages(&engine);
    jui_replay_init(&replay, 1);
    CHECK(test, !jui_snapshot_due(&engine, &replay));
    replay.boundaries = jui_replay_boundary_surface;
    CHECK(test, jui_snapshot_due(&engine, &replay));
    jui_snapshot_frame(&engine, &replay);
    CHECK(test, !jui_snapshot_due(&engine, &replay));
    CHECK(test, replay.header.entries > 2);
}

static JuiBytes greeting_program(void) {
    records_program_reset(&program_writer);
    records_program_emit(&program_writer, records_op_object, 0, 0);
    records_program_text(&program_writer, records_op_call, (const uint8_t *)"fetchGreeting", 13);
    records_program_resolve(&program_writer, 0, RECORDS_NONE);
    JuiBytes program = {greeting_bytes, records_program_finish(&program_writer, greeting_bytes, sizeof greeting_bytes)};
    return program;
}

static void greeting_screen(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_component(target, slot_root, "root", "Text");
    kit_program(target, slot_root, "text", greeting_program());
    kit_viewport(target, 300, 200);
}

static uint32_t agent_calls(const JuiEngine *target) {
    JuiBytes outbox = jui_engine_outbox(target);
    uint32_t found = 0;
    RecordsHeader header;
    for (uint32_t offset = 0; offset + sizeof header <= outbox.length; offset += header.length) {
        memcpy(&header, outbox.bytes + offset, sizeof header);
        found += header.kind == records_kind_agent_call ? 1 : 0;
        offset += header.length == 0 ? outbox.length : 0;
    }
    return found;
}

static void reply(JuiEngine *target, uint32_t code) {
    uint8_t value[128];
    RecordsWriter records;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"Hello", 5);
    uint32_t length = records_program_finish(&program_writer, value, sizeof value);
    records_writer_open(&records, answer_bytes, sizeof answer_bytes, 1);
    RecordsFunctionResult *result = records_writer_start(&records, records_kind_function_result, 0);
    result->code = code;
    result->call_id = records_writer_tail(&records, "r1", 2);
    result->value = records_writer_tail(&records, value, length);
    result->message = records_writer_tail(&records, "", 0);
    kit_raw(target, answer_bytes, records_writer_finish(&records));
}

static void answer(JuiEngine *target) {
    reply(target, 0);
}

static void answer_both(void) {
    jui_engine_outbox_clear(&engine);
    jui_engine_outbox_clear(&twin);
    answer(&engine);
    answer(&twin);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
}

static bool same_outbox(void) {
    JuiBytes mine = jui_engine_outbox(&engine);
    JuiBytes theirs = jui_engine_outbox(&twin);
    return mine.length == theirs.length && (mine.length == 0 || memcmp(mine.bytes, theirs.bytes, mine.length) == 0);
}

static void a_pending_agent_call_survives_a_snapshot(ctest_t *test) {
    greeting_screen(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, agent_calls(&engine), 1);
    CHECK(test, restore_with(snapshot_log(), greeting_screen));
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, agent_calls(&twin), 0);
    uint64_t waiting = engine.frame.digest;
    CHECK_EQ_U64(test, twin.frame.digest, waiting);
    answer_both();
    CHECK(test, engine.frame.digest != waiting);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
    CHECK(test, same_outbox());
}

static void an_answered_agent_call_survives_a_snapshot(ctest_t *test) {
    greeting_screen(&engine);
    jui_engine_frame(&engine);
    answer(&engine);
    CHECK(test, restore_with(snapshot_log(), greeting_screen));
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, agent_calls(&twin), 0);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void a_queued_agent_error_survives_a_snapshot(ctest_t *test) {
    greeting_screen(&engine);
    jui_engine_frame(&engine);
    reply(&engine, records_code_expression_error);
    CHECK(test, restore_with(snapshot_log(), greeting_screen));
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK(test, jui_engine_outbox(&engine).length > 0);
    CHECK(test, same_outbox());
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void a_held_press_survives_a_snapshot(ctest_t *test) {
    agent_messages(&engine);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    KitPlace place = {20, 10, 1000};
    kit_pointer_at(&engine, records_pointer_down, place);
    CHECK(test, engine.press.armed);
    CHECK(test, restore(snapshot_log()));
    CHECK(test, twin.press.armed);
    CHECK_EQ_U64(test, twin.press.place.row, engine.press.place.row);
    CHECK_EQ_U64(test, twin.press.down, engine.press.down);
    CHECK(test, engine.drag.follows != 0 && twin.drag.follows == engine.drag.follows);
    place.time += jui_long_press_us;
    kit_pointer_at(&engine, records_pointer_move, place);
    kit_pointer_at(&twin, records_pointer_move, place);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK(test, !engine.press.armed);
    CHECK(test, !twin.press.armed);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static SdkSize marker_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(marker_side, marker_side) : 0;
}

static void marker_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    SdkPoint hovered = sdk_hover_point(node);
    if (hovered != sdk_hover_none) {
        sdk_rect(point, hovered, sdk_box_divider);
    }
}

static const SdkComponent marker_components[] = {{0, marker_measure, marker_paint, 0, 0}};
static const SdkPackage marker_package = {
    .abi_hash = sdk_abi_hash, .catalog_hash = marker_hash, .component_count = 1, .components = marker_components};

static void marker_screen(JuiEngine *target) {
    static const uint32_t children[] = {slot_item};
    jui_engine_init(target);
    kit_create(target);
    kit_catalog(target, 1, "https://example.org/marker.json", marker_hash);
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, children, 1);
    kit_typed(target, slot_item, 1, 0);
    (void)jui_engine_register(target, &marker_package);
}

static void a_hover_point_survives_a_snapshot(ctest_t *test) {
    marker_screen(&engine);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    uint64_t rest = engine.frame.digest;
    kit_pointer(&engine, records_pointer_move, 30, 20);
    CHECK_EQ_U64(test, engine.focus.hover_at, sdk_point(30, 20));
    CHECK(test, restore_with(snapshot_log(), marker_screen));
    CHECK_EQ_U64(test, twin.focus.hover_at, engine.focus.hover_at);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK(test, engine.frame.digest != rest);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void the_resting_pointer_survives_a_snapshot(ctest_t *test) {
    agent_messages(&engine);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_move, 20, 10);
    kit_scroll(&engine, 20, 10, 30);
    CHECK(test, restore(snapshot_log()));
    CHECK(test, twin.drag.mouse_known && twin.drag.hover_again && twin.drag.hover_due == engine.drag.hover_due);
    CHECK_EQ_U64(test, twin.drag.mouse, sdk_point(20, 10));
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.focus.hover_row, engine.focus.hover_row);
    CHECK_EQ_U64(test, twin.focus.hover_at, engine.focus.hover_at);
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void reset_theme(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    jui_host_phone(false);
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, JUI_THEME_SCALE_PERCENT_MIN));
}

static uint64_t frame_digest_after_reset(ctest_t *test, uint64_t plain_digest) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMPACT));
    jui_host_phone(true);
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_DARK, JUI_THEME_CONTRAST_HIGH, JUI_THEME_MOTION_REDUCED, 150));
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.digest != plain_digest);
    return engine.frame.digest;
}

static void a_non_default_theme_survives_a_snapshot(ctest_t *test) {
    reset_theme(test);
    agent_messages(&engine);
    kit_viewport(&engine, 300, 200);
    kit_frame(&engine, 1766000000000u);
    jui_engine_frame(&engine);
    uint64_t themed_digest = frame_digest_after_reset(test, engine.frame.digest);
    uint32_t themed_height = jui_host_token(sdk_token_control_height);
    uint32_t themed_color = jui_host_token(sdk_token_color_container);
    JuiHostTheme saved = jui_host_theme_state();
    JuiBytes log = snapshot_log();
    reset_theme(test);
    CHECK(test, restore(log));
    JuiHostTheme restored = jui_host_theme_state();
    CHECK(test, memcmp(&restored, &saved, sizeof saved) == 0);
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_MATERIAL);
    CHECK_EQ_U64(test, jui_host_mode(), JUI_THEME_MODE_DARK);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_height), themed_height);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_color_container), themed_color);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.frame.digest, themed_digest);
    reset_theme(test);
}

static void a_theme_out_of_range_is_refused(ctest_t *test) {
    reset_theme(test);
    agent_messages(&engine);
    kit_frame(&engine, 1766000000000u);
    size_t theme = offsetof(JuiSnapshotState, theme) + offsetof(JuiSnapshotTheme, theme);
    size_t scale = offsetof(JuiSnapshotState, theme) + offsetof(JuiSnapshotTheme, text_scale_percent);
    CHECK_EQ_U64(test, status_with_bytes(theme, 0xff, 1), jui_snapshot_malformed);
    CHECK_EQ_U64(test, status_with_bytes(scale, 0, sizeof(uint16_t)), jui_snapshot_malformed);
    reset_theme(test);
}

static void too_many_gutter_notes_are_refused(ctest_t *test) {
    reset_theme(test);
    agent_messages(&engine);
    kit_frame(&engine, 1766000000000u);
    size_t count = offsetof(JuiSnapshotState, gutter_count);
    CHECK_EQ_U64(test, status_with_bytes(count, jui_snapshot_gutter_cap, 1), jui_snapshot_ok);
    CHECK_EQ_U64(test, status_with_bytes(count, jui_snapshot_gutter_cap + 1, 1), jui_snapshot_malformed);
}

CTEST_SUITE("snapshot",
            { "too_many_gutter_notes_are_refused", too_many_gutter_notes_are_refused },
            { "the_resting_pointer_survives_a_snapshot", the_resting_pointer_survives_a_snapshot },
            { "a_hover_point_survives_a_snapshot", a_hover_point_survives_a_snapshot },
            { "restored_state_draws_the_same", restored_state_draws_the_same },
            { "a_non_default_theme_survives_a_snapshot", a_non_default_theme_survives_a_snapshot },
            { "a_theme_out_of_range_is_refused", a_theme_out_of_range_is_refused },
            { "local_texts_are_restored", local_texts_are_restored },
            { "typed_texts_that_are_cut_short_are_refused", typed_texts_that_are_cut_short_are_refused },
            { "lost_start_is_not_a_snapshot", lost_start_is_not_a_snapshot },
            { "boundaries_make_snapshots_due", boundaries_make_snapshots_due },
            { "a_pending_agent_call_survives_a_snapshot", a_pending_agent_call_survives_a_snapshot },
            { "an_answered_agent_call_survives_a_snapshot", an_answered_agent_call_survives_a_snapshot },
            { "a_queued_agent_error_survives_a_snapshot", a_queued_agent_error_survives_a_snapshot },
            { "an_erased_secret_is_not_in_a_snapshot", an_erased_secret_is_not_in_a_snapshot },
            { "hiding_a_field_forgets_what_was_typed_while_it_showed", hiding_a_field_forgets_what_was_typed_while_it_showed },
            { "a_held_press_survives_a_snapshot", a_held_press_survives_a_snapshot })
