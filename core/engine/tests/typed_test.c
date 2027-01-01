#include <stddef.h>
#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_name,
    slot_mail,
    slot_note,
    slot_guests,
    view_width = 400,
    view_height = 200,
    start_us = 1000000,
    pace_us = 100000,
    between_us = 3000000,
    told_us = 30000000,
    slot_panel = 5,
    slot_option = 6,
    catalog = 1,
    panel_hash = 0x1992,
    picker_hash = 0x1788,
    picker_height = 40
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static _Alignas(8) uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static JuiBytes held_at(const JuiEngine *target, const char *path) {
    const JuiData *data = &target->data;
    return jui_data_text(data, jui_data_find(data, jui_data_root(data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)}));
}

static JuiBytes held(const JuiEngine *target) {
    return held_at(target, "/name");
}

static void turn(JuiEngine *target, uint64_t time) {
    kit_tick(target, time);
    jui_engine_frame(target);
}

static void page(JuiEngine *target, const char *variant) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, view_width, view_height);
    kit_component(target, slot_root, "root", "TextField");
    kit_text(target, slot_root, "label", "Name");
    kit_text(target, slot_root, "variant", variant);
    kit_bound(target, slot_root, "value", "/name");
    kit_data_text(target, "/name", "");
    turn(target, 1);
}

static uint64_t typed(JuiEngine *target, const char *variant, const char *text) {
    page(target, variant);
    kit_key(target, records_key_named_base + records_named_tab, 0);
    uint64_t time = start_us;
    for (uint32_t i = 0; text[i] != 0; i++) {
        const char letter[] = {text[i], 0};
        turn(target, time);
        kit_type(target, letter);
        jui_engine_frame(target);
        time += pace_us;
    }
    return time - pace_us;
}

static bool restore(JuiBytes log) {
    uint32_t offset = 0;
    static JuiSnapshotState state;
    if (jui_snapshot_find(log, &offset, &state) != jui_snapshot_ok) {
        return false;
    }
    page(&twin, "shortText");
    JuiReplayEntry entry;
    bool applied = true;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && applied) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return applied;
}

static void answer(JuiEngine *target, const char *text, uint64_t time) {
    turn(target, time);
    kit_data_text(target, "/name", text);
    jui_engine_frame(target);
}

static void a_letter_between_holds_three_seconds_the_start_thirty(ctest_t *test) {
    uint64_t last = typed(&engine, "shortText", "hel");
    answer(&engine, "h", last + between_us - 1);
    CHECK(test, kit_text_is(held(&engine), "hel"));
    answer(&engine, "", last + told_us - 1);
    CHECK(test, kit_text_is(held(&engine), "hel"));
    answer(&engine, "", last + told_us);
    CHECK(test, kit_text_is(held(&engine), ""));
    last = typed(&engine, "shortText", "hel");
    answer(&engine, "h", last + between_us);
    CHECK(test, kit_text_is(held(&engine), "h"));
}

static void the_newest_text_ends_the_wait(ctest_t *test) {
    uint64_t last = typed(&engine, "shortText", "hel");
    answer(&engine, "hel", last + pace_us);
    answer(&engine, "h", last + 2 * pace_us);
    CHECK(test, kit_text_is(held(&engine), "h"));
}

static void a_snapshot_keeps_what_was_typed_over(ctest_t *test) {
    uint64_t last = typed(&engine, "shortText", "hel");
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    CHECK(test, restore(log));
    answer(&twin, "h", last + pace_us);
    answer(&engine, "h", last + pace_us);
    CHECK(test, kit_text_is(held(&twin), "hel"));
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

static void a_secret_is_kept_by_its_length(ctest_t *test) {
    uint64_t last = typed(&engine, "obscured", "abc");
    typed(&twin, "obscured", "xyz");
    CHECK(test, engine.typed.next == 3 && memcmp(&engine.typed, &twin.typed, sizeof engine.typed) == 0);
    answer(&engine, "a", last + pace_us);
    CHECK(test, kit_text_is(held(&engine), "abc"));
}

static void field(uint32_t slot, const char *name, const char *path) {
    kit_component(&engine, slot, name, slot == slot_guests ? "Slider" : "TextField");
    kit_text(&engine, slot, "label", name);
    kit_bound(&engine, slot, "value", path);
    kit_data_text(&engine, path, "");
}

static void type_and_leave(const char *text, uint64_t time) {
    turn(&engine, time);
    kit_type(&engine, text);
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
}

static const char last_path[] = "/the_guests_of_the_evening_at_the_long_table_by_the_window";

static double number_at(const JuiEngine *target, const char *path) {
    const JuiData *data = &target->data;
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    return jui_number_to_double(jui_data_number(data, jui_data_find(data, jui_data_root(data, 0), bytes)));
}

static void three_fields(uint32_t last) {
    const uint32_t all[] = {slot_name, slot_mail, last};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, 2 * view_height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, all, 3);
    kit_data_text(&engine, "/other", "0");
    field(slot_name, "name", "/name");
    field(slot_mail, "mail", "/mail");
    field(last, "note", last_path);
    turn(&engine, 1);
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    type_and_leave("hel", start_us);
    type_and_leave("x", start_us + pace_us);
}

static void a_letter_between_two_answers_leaves_every_text(ctest_t *test) {
    static const char words[] = "words that are longer than the record of a name and of a mail";
    three_fields(slot_note);
    kit_data_text(&engine, "/other", "1");
    CHECK(test, engine.data_unsettled);
    kit_type(&engine, words);
    CHECK(test, !engine.data_unsettled);
    kit_data_text(&engine, last_path, "");
    kit_data_text(&engine, "/mail", "");
    kit_data_text(&engine, "/name", "");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held_at(&engine, last_path), words));
    CHECK(test, kit_text_is(held_at(&engine, "/mail"), "x"));
    CHECK(test, kit_text_is(held_at(&engine, "/name"), "hel"));
}

static KitPlace on_slider(uint32_t left, uint64_t time) {
    uint32_t node = kit_node_of(&engine, slot_guests);
    uint32_t top = 0;
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        const JuiTarget *target = &engine.frame.targets[i];
        top = target->node == node ? (uint32_t)sdk_top(target->rect.point) + sdk_height(target->rect.size) / 2 : top;
    }
    return (KitPlace){left, top, time};
}

static void a_drag_between_two_answers_leaves_every_text(ctest_t *test) {
    three_fields(slot_guests);
    kit_number(&engine, slot_guests, "max", 100);
    kit_data_number(&engine, last_path, 0);
    jui_engine_frame(&engine);
    kit_pointer_at(&engine, records_pointer_down, on_slider(20, start_us + 3 * pace_us));
    jui_engine_frame(&engine);
    kit_data_text(&engine, "/other", "1");
    kit_pointer_at(&engine, records_pointer_move, on_slider(200, start_us + 4 * pace_us));
    CHECK(test, engine.data_unsettled);
    double dragged = number_at(&engine, last_path);
    CHECK(test, dragged > 0);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/mail", ""), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/name", ""), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held_at(&engine, "/mail"), "x"));
    CHECK(test, kit_text_is(held_at(&engine, "/name"), "hel"));
    CHECK(test, number_at(&engine, last_path) >= dragged && number_at(&engine, last_path) <= dragged);
}

static uint32_t typed_place(JuiBytes log) {
    uint32_t found = log.length;
    for (uint32_t i = 0; i + sizeof engine.typed.over <= log.length; i++) {
        found = memcmp(log.bytes + i, engine.typed.over, sizeof engine.typed.over) == 0 ? i : found;
    }
    return found;
}

static uint32_t with_damage(uint32_t member, uint32_t value) {
    typed(&engine, "shortText", "hel");
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t place = typed_place(log);
    if (place == log.length) {
        return 2;
    }
    memcpy(log_bytes + place + offsetof(JuiTyped, fields) + member, &value, sizeof value);
    return restore(log) ? 1 : 0;
}

static void a_damaged_length_is_refused_and_a_damaged_place_harmless(ctest_t *test) {
    CHECK_EQ_U64(test, with_damage(offsetof(JuiTypedField, length), jui_typed_path + 1), 0);
    CHECK_EQ_U64(test, with_damage(offsetof(JuiTypedField, length), UINT32_MAX), 0);
    CHECK_EQ_U64(test, with_damage(offsetof(JuiTypedField, saved), 1), 1);
    answer(&twin, "h", start_us + 3 * pace_us);
    CHECK(test, kit_text_is(held(&twin), "hel"));
}

static const char *const panel_texts[] = {"/open"};

static void panel_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
}

static SdkSize panel_measure(SdkNode node, SdkSize max) {
    sdk_constrain(sdk_child(node, 0), max);
    return sdk_child_size(sdk_child(node, 0));
}

static uint32_t panel_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_key || argument != sdk_key_escape) {
        return 0;
    }
    sdk_write_flag(node, sdk_model(0), 0);
    return 1;
}

static const SdkComponent panel_components[] = {{0, panel_measure, panel_paint, panel_event, 0}};

static const SdkPackage panels = {.abi_hash = sdk_abi_hash, .catalog_hash = panel_hash, .component_count = 1, .components = panel_components,
                                  .text_count = 1, .texts = panel_texts};

static void closed_from_a_field(void) {
    static const uint32_t child = slot_name;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, catalog, "https://example.org/panels.json", panel_hash);
    kit_typed(&engine, slot_panel, catalog, 0);
    kit_children(&engine, slot_panel, &child, 1);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, (const uint32_t[]){slot_panel}, 1);
    field(slot_name, "name", "/name");
    kit_data_flag(&engine, "/open", 1);
    (void)jui_engine_register(&engine, &panels);
    turn(&engine, 1);
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    turn(&engine, start_us);
    kit_type(&engine, "hel");
    jui_engine_frame(&engine);
    kit_key(&engine, records_key_named_base + records_named_escape, 0);
}

static bool flag_at(const char *path) {
    const JuiData *data = &engine.data;
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    return jui_data_flag(data, jui_data_find(data, jui_data_root(data, 0), bytes));
}

static void a_flag_written_beside_a_field_is_no_typing(ctest_t *test) {
    for (uint32_t frames = 0; frames < 2; frames++) {
        closed_from_a_field();
        if (frames > 0) {
            jui_engine_frame(&engine);
        }
        CHECK(test, !flag_at("/open"));
        kit_data_flag(&engine, "/open", 1);
        jui_engine_frame(&engine);
        CHECK(test, flag_at("/open"));
        answer(&engine, "h", start_us + pace_us);
        CHECK(test, kit_text_is(held(&engine), "hel"));
    }
}

static const char chosen_word[] = "Sofia";

static SdkSize option_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return sdk_size(view_width, picker_height);
}

static SdkSize picker_measure(SdkNode node, SdkSize max) {
    sdk_constrain(sdk_child(node, 0), max);
    return sdk_size(view_width, picker_height * 2);
}

static void picker_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_editor(node, 0, 0);
    sdk_focus(node, point, sdk_size(sdk_width(size), picker_height));
    sdk_place(sdk_child(node, 0), sdk_point(sdk_left(point), sdk_top(point) + picker_height), sdk_size(sdk_width(size), picker_height));
}

static uint32_t picker_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_change) {
        (void)sdk_action(node, 1);
        return 1;
    }
    if (kind == sdk_event_text) {
        return sdk_text_edit(node, 0, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
    }
    if (kind == sdk_event_key && argument == sdk_key_down) {
        sdk_focus_move(sdk_child(node, 0));
        return 1;
    }
    return 0;
}

static void option_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
}

static uint32_t option_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_key || argument != sdk_key_enter) {
        return 0;
    }
    SdkNode field = sdk_parent(node);
    sdk_scratch_clear();
    for (uint32_t i = 0; chosen_word[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)chosen_word[i]);
    }
    sdk_write_text(field, 0, sdk_ref_scratch);
    (void)sdk_action(field, 1);
    sdk_focus_move(field);
    (void)sdk_text_edit(field, 0, sdk_edit_caret_to, sizeof chosen_word - 1);
    return 1;
}

static const SdkComponent picker_components[] = {
    {0, picker_measure, picker_paint, picker_event, 0},
    {0, option_measure, option_paint, option_event, 0},
};

static const SdkPackage pickers = {.abi_hash = sdk_abi_hash, .catalog_hash = picker_hash, .component_count = 2, .components = picker_components};

static void picker_page(JuiEngine *target) {
    static const uint32_t root_child = slot_panel;
    static const uint32_t child = slot_option;
    static const char key_name[] = "name";
    static const char act_name[] = "q";
    static uint8_t bytes[64];
    static RecordsProgramWriter program;
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)key_name, sizeof key_name - 1);
    records_program_text(&program, records_op_string, (const uint8_t *)act_name, sizeof act_name - 1);
    records_program_emit(&program, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program, bytes, sizeof bytes);
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, view_width, view_height);
    kit_catalog(target, catalog, "https://example.org/pickers.json", picker_hash);
    kit_typed(target, slot_panel, catalog, 0);
    kit_slot_bound(target, slot_panel, 0, "/name");
    kit_slot_program(target, slot_panel, 1, (JuiBytes){bytes, length});
    kit_typed(target, slot_option, catalog, 1);
    kit_children(target, slot_panel, &child, 1);
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, &root_child, 1);
    kit_data_text(target, "/name", "");
    (void)jui_engine_register(target, &pickers);
    turn(target, 1);
}

static void choose_option(JuiEngine *target) {
    turn(target, start_us);
    kit_type(target, "S");
    jui_engine_frame(target);
    turn(target, start_us + pace_us);
    kit_type(target, "o");
    jui_engine_frame(target);
    turn(target, start_us + 2 * pace_us);
    kit_key(target, records_key_named_base + records_named_arrow_down, 0);
    jui_engine_frame(target);
    turn(target, start_us + 3 * pace_us);
    kit_key(target, records_key_named_base + records_named_enter, 0);
    jui_engine_frame(target);
}

static void pick_option(JuiEngine *target) {
    picker_page(target);
    kit_key(target, records_key_named_base + records_named_tab, 0);
    choose_option(target);
}

static void a_choice_keeps_earlier_letters_and_allows_clearing(ctest_t *test) {
    pick_option(&engine);
    CHECK(test, kit_text_is(held(&engine), "Sofia"));
    answer(&engine, "So", start_us + 4 * pace_us);
    CHECK(test, kit_text_is(held(&engine), "Sofia"));
    answer(&engine, "S", start_us + 5 * pace_us);
    CHECK(test, kit_text_is(held(&engine), "Sofia"));
    answer(&engine, "", start_us + 6 * pace_us);
    CHECK(test, kit_text_is(held(&engine), ""));
}

static void typing_after_a_choice_keeps_empty_out_again(ctest_t *test) {
    pick_option(&engine);
    turn(&engine, start_us + 4 * pace_us);
    kit_type(&engine, "!");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held(&engine), "Sofia!"));
    answer(&engine, "", start_us + 5 * pace_us);
    CHECK(test, kit_text_is(held(&engine), "Sofia!"));
}

static void tap_slot(JuiEngine *target, uint32_t slot, uint64_t time) {
    uint32_t node = kit_node_of(target, slot);
    for (uint32_t i = 0; i < target->frame.target_count; i++) {
        const JuiTarget *item = &target->frame.targets[i];
        if (item->node == node) {
            uint32_t left = (uint32_t)sdk_left(item->rect.point) + sdk_width(item->rect.size) / 2;
            uint32_t top = (uint32_t)sdk_top(item->rect.point) + sdk_height(item->rect.size) / 2;
            kit_click_at(target, (KitPlace){left, top, time});
            return;
        }
    }
}

static void typing_another_field_after_a_choice_keeps_empty_out(ctest_t *test) {
    static const uint32_t children[] = {slot_mail, slot_panel};
    picker_page(&engine);
    field(slot_mail, "mail", "/mail");
    kit_children(&engine, slot_root, children, 2);
    turn(&engine, 2);
    tap_slot(&engine, slot_panel, start_us);
    choose_option(&engine);
    CHECK(test, kit_text_is(held(&engine), "Sofia"));
    tap_slot(&engine, slot_mail, start_us + 4 * pace_us);
    turn(&engine, start_us + 5 * pace_us);
    kit_type(&engine, "Eva");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held_at(&engine, "/mail"), "Eva"));
    turn(&engine, start_us + 6 * pace_us);
    kit_data_container(&engine, "/", records_value_object);
    kit_data_text(&engine, "/name", "Sofia");
    kit_data_text(&engine, "/mail", "");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held(&engine), "Sofia"));
    CHECK(test, kit_text_is(held_at(&engine, "/mail"), "Eva"));
    turn(&engine, start_us + 7 * pace_us);
    kit_data_text(&engine, "/mail", "");
    jui_engine_frame(&engine);
    CHECK(test, kit_text_is(held_at(&engine, "/mail"), "Eva"));
}

CTEST_SUITE("typed",
            {"a_letter_between_holds_three_seconds_the_start_thirty", a_letter_between_holds_three_seconds_the_start_thirty},
            {"the_newest_text_ends_the_wait", the_newest_text_ends_the_wait},
            {"a_snapshot_keeps_what_was_typed_over", a_snapshot_keeps_what_was_typed_over},
            {"a_secret_is_kept_by_its_length", a_secret_is_kept_by_its_length},
            {"a_letter_between_two_answers_leaves_every_text", a_letter_between_two_answers_leaves_every_text},
            {"a_drag_between_two_answers_leaves_every_text", a_drag_between_two_answers_leaves_every_text},
            {"a_damaged_length_is_refused_and_a_damaged_place_harmless", a_damaged_length_is_refused_and_a_damaged_place_harmless},
            {"a_flag_written_beside_a_field_is_no_typing", a_flag_written_beside_a_field_is_no_typing},
            {"a_choice_keeps_earlier_letters_and_allows_clearing", a_choice_keeps_earlier_letters_and_allows_clearing},
            {"typing_after_a_choice_keeps_empty_out_again", typing_after_a_choice_keeps_empty_out_again},
            {"typing_another_field_after_a_choice_keeps_empty_out", typing_another_field_after_a_choice_keeps_empty_out})
