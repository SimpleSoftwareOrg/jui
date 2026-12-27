#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "core/components/basic/basic.h"
#include "kit.h"

enum {
    slot_root,
    slot_title,
    slot_controls,
    slot_list,
    slot_note,
    slot_pay,
    slot_label,
    slot_agree,
    slot_item,
    key_tab = records_key_named_base + 3,
    key_space = ' ',
    key_enter = records_key_named_base,
    key_left = records_key_named_base + 5,
    key_backspace = records_key_named_base + 1,
    key_home = records_key_named_base + 9,
    key_delete = records_key_named_base + 2,
    key_a = 'a'
};

static JuiEngine engine;
static JuiEngine twin;

static void put_controls(JuiEngine *target) {
    static const uint32_t row[] = {slot_pay, slot_agree};
    static const uint32_t label[] = {slot_label};
    kit_component(target, slot_agree, "agree", "CheckBox");
    kit_text(target, slot_agree, "label", "Agree");
    kit_bound(target, slot_agree, "value", "/agree");
    kit_component(target, slot_note, "note", "TextField");
    kit_bound(target, slot_note, "value", "/note");
    kit_component(target, slot_controls, "controls", "Row");
    kit_children(target, slot_controls, row, 2);
    kit_component(target, slot_pay, "pay", "Button");
    kit_children(target, slot_pay, label, 1);
    kit_action(target, slot_pay, "pay", "/total");
    kit_component(target, slot_label, "label", "Text");
    kit_text(target, slot_label, "text", "Pay");
}

static void put_items(JuiEngine *target, uint32_t count) {
    static const char *const names[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"};
    static char path[32];
    kit_data_container(target, "/items", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(target, path, names[i % 10]);
    }
}

static void till(JuiEngine *target, uint32_t count) {
    static const uint32_t root[] = {slot_title, slot_controls, slot_list, slot_note};
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, 400, 600);
    kit_component(target, slot_title, "title", "Text");
    kit_text(target, slot_title, "text", "Till");
    put_controls(target);
    kit_component(target, slot_list, "list", "List");
    kit_template(target, slot_list, slot_item, "/items");
    kit_component(target, slot_item, "item", "Text");
    kit_bound(target, slot_item, "text", "name");
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, root, 4);
    put_items(target, count);
    jui_engine_frame(target);
}

static uint32_t point_of(uint32_t slot) {
    return engine.frame.point[kit_node_of(&engine, slot)];
}

static uint32_t size_of(uint32_t slot) {
    return engine.frame.size[kit_node_of(&engine, slot)];
}

static void column_places_children(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, point_of(slot_title), sdk_point(0, 0));
    CHECK_EQ_U64(test, size_of(slot_title), sdk_size(400, 22));
    CHECK_EQ_U64(test, point_of(slot_controls), sdk_point(0, 30));
    CHECK_EQ_U64(test, size_of(slot_controls), sdk_size(400, 32));
    CHECK_EQ_U64(test, point_of(slot_list), sdk_point(0, 70));
    CHECK_EQ_U64(test, size_of(slot_list), sdk_size(400, 82));
    CHECK_EQ_U64(test, point_of(slot_note), sdk_point(0, 160));
    CHECK_EQ_U64(test, size_of(slot_note), sdk_size(400, 32));
}

static void each_child_location_keeps_its_child(ctest_t *test) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 600);
    kit_component(&engine, slot_title, "title", "Text");
    kit_text(&engine, slot_title, "text", "Trigger");
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "Content");
    kit_component(&engine, slot_root, "root", "Column");
    kit_child_at(&engine, slot_root, "trigger", slot_title);
    kit_child_at(&engine, slot_root, "content", slot_note);
    kit_child_at(&engine, slot_root, "trigger", slot_title);
    jui_engine_frame(&engine);
    uint32_t root = kit_node_of(&engine, slot_root);
    CHECK_EQ_U64(test, engine.frame.count[root], 2);
    CHECK(test, kit_node_of(&engine, slot_title) != jui_row_none);
    CHECK(test, sdk_top(point_of(slot_note)) > sdk_top(point_of(slot_title)));
}

static void row_places_children(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, point_of(slot_pay), sdk_point(0, 30));
    CHECK_EQ_U64(test, size_of(slot_pay), sdk_size(54, 32));
    CHECK_EQ_U64(test, point_of(slot_label), sdk_point(15, 35));
    CHECK_EQ_U64(test, point_of(slot_agree), sdk_point(62, 30));
    CHECK_EQ_U64(test, size_of(slot_agree), sdk_size(64, 32));
}

static uint32_t find_draw(uint32_t kind, const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == kind && (text == 0 || kit_text_is(jui_engine_draw_text(&engine, draw), text))) {
            return i;
        }
    }
    return UINT32_MAX;
}

static void draws_text_and_boxes(ctest_t *test) {
    till(&engine, 3);
    uint32_t title = find_draw(jui_draw_text, "Till");
    CHECK(test, title != UINT32_MAX);
    CHECK_EQ_U64(test, engine.frame.draws[title].point, sdk_point(0, 0));
    CHECK(test, find_draw(jui_draw_text, "Pay") != UINT32_MAX);
    CHECK(test, find_draw(jui_draw_text, "C") != UINT32_MAX);
    CHECK(test, find_draw(jui_draw_rect, 0) != UINT32_MAX);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, engine.frame.target_count, 3);
}

static const RecordsAction *first_action(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    if (outbox.length == 0 || records_check(outbox.bytes, outbox.length) == 0) {
        return 0;
    }
    const void *view = outbox.bytes;
    const RecordsHeader *header = view;
    return header->kind == records_kind_action ? view : 0;
}

static int payload_has_text(const RecordsAction *action, const char *text) {
    const uint8_t *program = records_span_bytes(&action->header, action->payload);
    RecordsOp instruction = {0, 0, 0, 0, 0};
    for (uint32_t i = 0; records_program_op(program, action->payload.length, i, &instruction); i++) {
        JuiBytes bytes = {program + instruction.offset, instruction.length};
        if (instruction.code == records_op_string && kit_text_is(bytes, text)) {
            return 1;
        }
    }
    return 0;
}

static void button_click_emits_action(ctest_t *test) {
    till(&engine, 3);
    kit_data_number(&engine, "/total", 12.5);
    kit_frame(&engine, 1234);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_click_at(&engine, (KitPlace){20, 40, jui_shown_us}), jui_apply_ok);
    const RecordsAction *action = first_action();
    CHECK(test, action != 0);
    if (action == 0) {
        return;
    }
    CHECK_EQ_U64(test, action->component, slot_pay);
    CHECK_EQ_U64(test, action->surface, kit_surface);
    CHECK_EQ_U64(test, action->time, 1234);
    CHECK_EQ_U64(test, action->header.cause, action->input);
    CHECK(test, action->digest != 0);
    CHECK_EQ_U64(test, action->digest, engine.frame.digest);
    CHECK_EQ_U64(test, action->seen, engine.protocol_sequence);
    const uint8_t *payload = records_span_bytes(&action->header, action->payload);
    CHECK(test, records_program_check(payload, action->payload.length, true));
    CHECK(test, payload_has_text(action, "pay") && payload_has_text(action, "total"));
    jui_engine_outbox_clear(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void a_press_held_across_six_updates_still_acts(ctest_t *test) {
    till(&engine, 3);
    kit_data_number(&engine, "/total", 12.5);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_pointer_at(&engine, records_pointer_down, (KitPlace){20, 40, 300000}), jui_apply_ok);
    for (uint32_t i = 0; i < 6; i++) {
        put_controls(&engine);
        put_items(&engine, 4 + i);
        kit_data_number(&engine, "/count", (double)i);
        kit_frame(&engine, 2000 + i * 16000);
        jui_engine_frame(&engine);
    }
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, kit_pointer_at(&engine, records_pointer_up, (KitPlace){20, 40, 400000}), jui_apply_ok);
    const RecordsAction *action = first_action();
    CHECK(test, action != 0 && action->component == slot_pay);
}

static void a_button_moved_away_while_held_gives_no_action(ctest_t *test) {
    static const uint32_t moved[] = {slot_title, slot_list, slot_controls, slot_note};
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_pointer(&engine, records_pointer_down, 20, 40), jui_apply_ok);
    kit_children(&engine, slot_root, moved, 4);
    jui_engine_frame(&engine);
    CHECK(test, sdk_top(point_of(slot_controls)) > 40);
    CHECK_EQ_U64(test, kit_pointer(&engine, records_pointer_up, 20, 40), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void press_outside_does_not_act(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_pointer(&engine, records_pointer_down, 20, 40), jui_apply_ok);
    CHECK_EQ_U64(test, kit_pointer(&engine, records_pointer_up, 300, 500), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, kit_click(&engine, 300, 500), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static uint32_t data_node(const char *path) {
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    return jui_data_find(&engine.data, jui_data_root(&engine.data, engine.surface), bytes);
}

static uint32_t data_flag(const char *path) {
    uint32_t node = data_node(path);
    return jui_data_kind(&engine.data, node) == jui_kind_bool ? jui_data_flag(&engine.data, node) : 2;
}

static void check_box_writes_its_binding(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_click(&engine, 70, 40), jui_apply_ok);
    CHECK_EQ_U64(test, data_flag("/agree"), 1);
    CHECK(test, jui_component_dirty(&engine.tables, jui_component_row(&engine.tables, slot_agree)));
    jui_engine_frame(&engine);
    CHECK(test, find_draw(jui_draw_rect, 0) != UINT32_MAX);
    CHECK_EQ_U64(test, kit_key(&engine, key_space, 0), jui_apply_ok);
    CHECK_EQ_U64(test, data_flag("/agree"), 0);
}

static JuiBytes data_text(const char *path) {
    return jui_data_text(&engine.data, data_node(path));
}

static void field_edits_its_binding(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_click(&engine, 20, 170), jui_apply_ok);
    CHECK_EQ_U64(test, kit_type(&engine, "abc"), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "abc"));
    CHECK_EQ_U64(test, kit_key(&engine, key_left, 0), jui_apply_ok);
    CHECK_EQ_U64(test, kit_key(&engine, key_backspace, 0), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "ac"));
    CHECK_EQ_U64(test, kit_key(&engine, key_a, records_modifier_control), jui_apply_ok);
    CHECK_EQ_U64(test, kit_type(&engine, "z"), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "z"));
    jui_engine_frame(&engine);
    CHECK(test, find_draw(jui_draw_text, "z") != UINT32_MAX);
    CHECK_EQ_U64(test, engine.focus.caret, 1);
}

static void field_handles_utf8(ctest_t *test) {
    till(&engine, 3);
    kit_click(&engine, 20, 170);
    CHECK_EQ_U64(test, kit_type(&engine, "\xe2\x98\x83x"), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "\xe2\x98\x83x"));
    kit_key(&engine, key_home, 0);
    kit_key(&engine, key_delete, 0);
    CHECK(test, kit_text_is(data_text("/note"), "x"));
}

static uint32_t focus_row(uint32_t slot) {
    return jui_component_row(&engine.tables, slot);
}

static void tab_moves_focus_in_order(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_key(&engine, key_tab, 0), jui_apply_ok);
    CHECK_EQ_U64(test, engine.focus.row, focus_row(slot_pay));
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, focus_row(slot_agree));
    kit_key(&engine, key_tab, 0);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, focus_row(slot_pay));
    kit_key(&engine, key_tab, records_modifier_shift);
    CHECK_EQ_U64(test, engine.focus.row, focus_row(slot_note));
    kit_key(&engine, key_tab, records_modifier_shift);
    kit_key(&engine, key_tab, records_modifier_shift);
    CHECK_EQ_U64(test, kit_key(&engine, key_enter, 0), jui_apply_ok);
    CHECK(test, first_action() != 0);
}

static void list_renders_a_window(ctest_t *test) {
    till(&engine, 200);
    uint32_t list = kit_node_of(&engine, slot_list);
    CHECK_EQ_U64(test, engine.frame.count[list], jui_list_window);
    CHECK_EQ_U64(test, engine.frame.index[kit_first_item(&engine, list)], 0);
    CHECK_EQ_U64(test, kit_scroll(&engine, 10, 100, 300), jui_apply_ok);
    jui_engine_frame(&engine);
    list = kit_node_of(&engine, slot_list);
    CHECK_EQ_U64(test, engine.frame.index[kit_first_item(&engine, list)], 10);
    CHECK(test, engine.frame.nodes < jui_list_window + 10);
    kit_scroll(&engine, 10, 100, -150);
    jui_engine_frame(&engine);
    list = kit_node_of(&engine, slot_list);
    CHECK_EQ_U64(test, engine.frame.index[kit_first_item(&engine, list)], 5);
}

static void same_records_same_digest(ctest_t *test) {
    till(&engine, 3);
    till(&twin, 3);
    CHECK_EQ_U64(test, engine.frame.digest, twin.frame.digest);
    kit_data_text(&twin, "/items/1/name", "Q");
    jui_engine_frame(&twin);
    CHECK(test, engine.frame.digest != twin.frame.digest);
    kit_data_text(&engine, "/items/1/name", "Q");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, twin.frame.digest);
}

static void unaligned_record_is_refused(ctest_t *test) {
    static _Alignas(records_align) uint8_t buffer[sizeof(RecordsCommit) + 1];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof(RecordsCommit), 1);
    CHECK(test, records_writer_start(&writer, records_kind_commit, 0) != NULL);
    uint32_t length = records_writer_finish(&writer);
    CHECK_EQ_U64(test, length, sizeof(RecordsCommit));
    jui_engine_init(&engine);
    JuiBytes aligned = {buffer, length};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, aligned), jui_apply_ok);
    memmove(buffer + 1, buffer, length);
    JuiBytes shifted = {buffer + 1, length};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, shifted), jui_apply_malformed);
}

static void bad_records_are_refused(ctest_t *test) {
    static _Alignas(8) uint8_t short_record[8] = {8, 0, 0, 0, 1, 0, 0, 0};
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_raw(&engine, short_record, sizeof short_record), jui_apply_malformed);
    CHECK_EQ_U64(test, kit_component(&engine, slot_title, "title", "Text"), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_text(&engine, slot_title, "text", "x"), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_delete(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_delete(&engine), jui_apply_integrity);
}

static void unknown_type_draws_nothing(ctest_t *test) {
    static const uint32_t root[] = {slot_title};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 600);
    kit_component(&engine, slot_title, "odd", "Gizmo");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, 2);
    CHECK_EQ_U64(test, engine.frame.draw_count, 0);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[1]), 0);
}

static void enums_arrive_as_names(ctest_t *test) {
    till(&engine, 3);
    kit_text(&engine, slot_controls, "justify", "end");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, point_of(slot_pay), sdk_point(400 - 126, 30));
}

static void surface_metadata_is_kept(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_metadata(&engine, "extensions"), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_metadata(&engine, "extensions"), jui_apply_ok);
    JuiBytes metadata = jui_surface_metadata(&engine.tables, kit_surface);
    CHECK_EQ_U64(test, metadata.length, strlen("extensions"));
    CHECK(test, metadata.bytes != NULL && memcmp(metadata.bytes, "extensions", metadata.length) == 0);
    CHECK_EQ_U64(test, kit_delete(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, jui_surface_metadata(&engine.tables, kit_surface).length, 0);
}

static uint32_t model_kind(const char *path) {
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    return jui_data_kind(&engine.data, jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), bytes));
}

static void data_delete_removes_a_value(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_data_delete(&engine, "/items/1/name"), jui_apply_ok);
    CHECK_EQ_U64(test, model_kind("/items/1/name"), jui_kind_absent);
    CHECK_EQ_U64(test, model_kind("/items/2/name"), jui_kind_string);
    CHECK_EQ_U64(test, kit_data_delete(&engine, "/not/there"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_delete(&engine, "/items"), jui_apply_ok);
    CHECK_EQ_U64(test, model_kind("/items"), jui_kind_absent);
}

static void data_delete_of_the_root_empties_the_model(ctest_t *test) {
    till(&engine, 3);
    till(&twin, 0);
    CHECK_EQ_U64(test, kit_data_delete(&twin, "/items"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_delete(&engine, ""), jui_apply_ok);
    CHECK_EQ_U64(test, model_kind(""), jui_kind_object);
    CHECK_EQ_U64(test, model_kind("/items"), jui_kind_absent);
    jui_engine_frame(&twin);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, twin.frame.digest);
}

CTEST_SUITE("engine",
            { "column_places_children", column_places_children },
            { "row_places_children", row_places_children },
            { "each_child_location_keeps_its_child", each_child_location_keeps_its_child },
            { "draws_text_and_boxes", draws_text_and_boxes },
            { "button_click_emits_action", button_click_emits_action },
            { "a_press_held_across_six_updates_still_acts", a_press_held_across_six_updates_still_acts },
            { "a_button_moved_away_while_held_gives_no_action", a_button_moved_away_while_held_gives_no_action },
            { "press_outside_does_not_act", press_outside_does_not_act },
            { "check_box_writes_its_binding", check_box_writes_its_binding },
            { "field_edits_its_binding", field_edits_its_binding },
            { "field_handles_utf8", field_handles_utf8 },
            { "tab_moves_focus_in_order", tab_moves_focus_in_order },
            { "list_renders_a_window", list_renders_a_window },
            { "same_records_same_digest", same_records_same_digest },
            { "bad_records_are_refused", bad_records_are_refused },
            { "unaligned_record_is_refused", unaligned_record_is_refused },
            { "unknown_type_draws_nothing", unknown_type_draws_nothing },
            { "enums_arrive_as_names", enums_arrive_as_names },
            { "data_delete_removes_a_value", data_delete_removes_a_value },
            { "data_delete_of_the_root_empties_the_model", data_delete_of_the_root_empties_the_model },
            { "surface_metadata_is_kept", surface_metadata_is_kept })
