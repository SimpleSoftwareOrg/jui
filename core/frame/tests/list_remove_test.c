#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"

enum {
    surface_id = 0,
    slot_root = 0,
    slot_owner = 1,
    slot_item = 2,
    slot_other = 3,
    long_key_len = 36,
    long_name_len = 40,
    row_store_count = 200,
    row_ticked_count = 120,
    short_count = 60,
    five_count = 5,
    small_count = 3,
    first_index = 0,
    middle_index = jui_selection_keys / 2,
    last_index = jui_selection_keys - 1,
    buffer_bytes = 2048
};

static JuiEngine engine;
static _Alignas(8) uint8_t record_buf[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t sequence = 1;
static char key_buf[64];
static char path_buf[64];

static RecordsSpan tail_bytes(const void *bytes, uint32_t length) {
    return records_writer_tail(&writer, bytes, length);
}

static RecordsSpan tail_text(const char *text) {
    return tail_bytes(text, (uint32_t)strlen(text));
}

static void *begin_record(uint32_t kind) {
    records_writer_open(&writer, record_buf, sizeof record_buf, sequence++);
    return records_writer_start(&writer, kind, 0);
}

static void send_record(void) {
    uint32_t length = records_writer_finish(&writer);
    (void)jui_engine_apply(&engine, (JuiBytes){record_buf, length});
}

static void open_surface(void) {
    RecordsCatalog *cat = begin_record(records_kind_catalog);
    cat->catalog_id = tail_text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    send_record();
    RecordsSurfaceCreate *surf = begin_record(records_kind_surface_create);
    surf->surface_id = tail_text("main");
    send_record();
    RecordsViewport *view = begin_record(records_kind_viewport);
    view->width = 400;
    view->height = 300;
    view->scale = 1024;
    send_record();
}

static void add_component(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *rec = begin_record(records_kind_component);
    rec->component = slot;
    rec->type = RECORDS_NONE;
    rec->component_id = tail_text(name);
    rec->type_name = tail_text(type);
    send_record();
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *rec = begin_record(records_kind_children);
    rec->component = slot;
    rec->key = RECORDS_NONE;
    rec->template = RECORDS_NONE;
    rec->count = count;
    rec->key_name = tail_text("children");
    rec->list = tail_bytes(kids, count * (uint32_t)sizeof *kids);
    send_record();
}

static void set_prop(uint32_t slot, const char *key, uint32_t kind, JuiBytes value) {
    RecordsProperty *rec = begin_record(records_kind_property);
    rec->component = slot;
    rec->key = RECORDS_NONE;
    rec->value = kind;
    rec->key_name = tail_text(key);
    rec->text = tail_bytes(value.bytes, value.length);
    send_record();
}

static void set_text(uint32_t slot, const char *key, const char *value) {
    set_prop(slot, key, records_value_string, (JuiBytes){(const uint8_t *)value, (uint32_t)strlen(value)});
}

static void set_binding(uint32_t slot, const char *key, const char *path) {
    uint8_t program[256];
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    set_prop(slot, key, records_value_program, (JuiBytes){program, records_program_finish(&prog, program, sizeof program)});
}

static void data_write(const char *path, uint32_t kind, double number, const char *text) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->value = kind;
    rec->number = number;
    rec->path = tail_text(path);
    rec->text = text != 0 ? tail_text(text) : (RecordsSpan){0, 0};
    send_record();
}

static void data_array(const char *path, double declared) {
    data_write(path, records_value_array, declared, 0);
}

static void data_text(const char *path, const char *text) {
    data_write(path, records_value_string, 0, text);
}

static void format_key(char *out, uint32_t index, bool long_keys) {
    if (long_keys) {
        memset(out, 'k', long_key_len);
        snprintf(out + long_key_len - 4, 5, "%04u", index);
        out[long_key_len] = 0;
    } else {
        snprintf(out, 8, "r%02u", index);
    }
}

static void setup_screen(uint32_t count, bool long_keys, const char *target_key) {
    static const uint32_t kids[] = {slot_owner, slot_item, slot_other};
    jui_engine_init(&engine);
    open_surface();
    add_component(slot_root, "root", "Column");
    set_children(slot_root, kids, 3);
    add_component(slot_owner, "owner", "Slider");
    set_binding(slot_owner, "min", "/picked");
    add_component(slot_item, "item", "Text");
    set_text(slot_item, "text", target_key);
    add_component(slot_other, "other", "Text");
    set_text(slot_other, "text", "extra");
    data_array("/picked", 0);
    for (uint32_t i = 0; i < count; i++) {
        format_key(key_buf, i, long_keys);
        snprintf(path_buf, sizeof path_buf, "/picked/%u", i);
        data_text(path_buf, key_buf);
    }
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static uint32_t node_for(uint32_t slot) {
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == slot) {
            return node;
        }
    }
    return sdk_node_none;
}

static uint32_t picked_node(void) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, surface_id), (JuiBytes){(const uint8_t *)"/picked", 7});
}

static bool entry_matches(uint32_t index, const char *expected) {
    uint32_t item = jui_data_item(&engine.data, picked_node(), index);
    JuiBytes text = jui_data_text(&engine.data, item);
    uint32_t want = (uint32_t)strlen(expected);
    return text.length == want && memcmp(text.bytes, expected, want) == 0;
}

static void check_without(ctest_t *test, uint32_t count, bool long_keys, uint32_t removed) {
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), count - 1);
    for (uint32_t i = 0; i < count - 1; i++) {
        format_key(key_buf, i < removed ? i : i + 1, long_keys);
        CHECK(test, entry_matches(i, key_buf));
    }
}

static void check_all(ctest_t *test, uint32_t count, bool long_keys) {
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), count);
    for (uint32_t i = 0; i < count; i++) {
        format_key(key_buf, i, long_keys);
        CHECK(test, entry_matches(i, key_buf));
    }
}

static uint32_t flip_at(uint32_t cause, uint32_t item_slot) {
    engine.input_cause = cause;
    sdk_list_flip(node_for(item_slot), node_for(slot_owner), jui_basic_slider_min, jui_basic_text_text);
    return engine.frame.refused;
}

static void remove_one_of_max_long_keys(ctest_t *test, uint32_t removed) {
    char target[64];
    format_key(target, removed, true);
    setup_screen(jui_selection_keys, true, target);
    CHECK_EQ_U64(test, flip_at(10 + removed, slot_item), 0);
    check_without(test, jui_selection_keys, true, removed);
    CHECK_EQ_U64(test, sdk_list_has(node_for(slot_item), node_for(slot_owner), jui_basic_slider_min, jui_basic_text_text), 0);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_all(test, jui_selection_keys, true);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_redo);
    CHECK(test, jui_frame_redo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_without(test, jui_selection_keys, true, removed);
}

static void max_long_keys_remove_first_middle_last(ctest_t *test) {
    remove_one_of_max_long_keys(test, first_index);
    remove_one_of_max_long_keys(test, middle_index);
    remove_one_of_max_long_keys(test, last_index);
}

static void half_full_store_keeps_every_other_key(ctest_t *test) {
    char target[64];
    char name[64];
    format_key(target, first_index, true);
    setup_screen(row_ticked_count, true, target);
    data_array("/rows", 0);
    memset(name, 'n', long_name_len);
    name[long_name_len] = 0;
    for (uint32_t i = 0; i < row_store_count; i++) {
        format_key(key_buf, i, true);
        snprintf(path_buf, sizeof path_buf, "/rows/%u/id", i);
        data_text(path_buf, key_buf);
        snprintf(path_buf, sizeof path_buf, "/rows/%u/name", i);
        data_text(path_buf, name);
    }
    CHECK(test, engine.data.arena.top > jui_data_arena_capacity / 2);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, flip_at(1, slot_item), 0);
    check_without(test, row_ticked_count, true, first_index);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_all(test, row_ticked_count, true);
    CHECK(test, jui_frame_redo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_without(test, row_ticked_count, true, first_index);
}

static uint32_t fill_arena(void) {
    static char block[1024];
    memset(block, 'f', sizeof block);
    uint32_t index = 0;
    for (uint32_t size = sizeof block; size >= 1; size >>= 1) {
        JuiScalar scalar = {jui_kind_string, false, {0, 0}, {(const uint8_t *)block, size}};
        for (;;) {
            snprintf(path_buf, sizeof path_buf, "/fill/%u", index);
            if (jui_data_put(&engine.data, surface_id, (JuiBytes){(const uint8_t *)path_buf, (uint32_t)strlen(path_buf)}, &scalar) != jui_data_ok) {
                break;
            }
            index++;
        }
    }
    return index;
}

static void full_store_remove_and_undo_are_atomic(ctest_t *test) {
    setup_screen(five_count, false, "r00");
    (void)fill_arena();
    JuiScalar one = {jui_kind_string, false, {0, 0}, {(const uint8_t *)"z", 1}};
    CHECK_EQ_U64(test, jui_data_put(&engine.data, surface_id, (JuiBytes){(const uint8_t *)"/extra", 6}, &one), jui_data_full);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)flip_at(1, slot_item);
    check_without(test, five_count, false, first_index);
    (void)fill_arena();
    CHECK(test, jui_frame_undo(&engine, surface_id) && engine.frame.refused == 1);
    CHECK(test, !jui_frame_redo(&engine, surface_id));
    check_without(test, five_count, false, first_index);
}

static void check_range(ctest_t *test, uint32_t start, uint32_t count) {
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), count);
    for (uint32_t idx = 0; idx < count; idx++) {
        format_key(key_buf, start + idx, false);
        CHECK(test, entry_matches(idx, key_buf));
    }
}

static void step_history(ctest_t *test, bool undo, uint32_t start, uint32_t count) {
    CHECK(test, undo ? jui_frame_undo(&engine, surface_id) : jui_frame_redo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_range(test, start, count);
}

static void two_unticks_same_input_do_not_coalesce(ctest_t *test) {
    setup_screen(five_count, false, "r00");
    set_text(slot_other, "text", "r01");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)flip_at(7, slot_item);
    (void)flip_at(7, slot_other);
    check_range(test, 2, 3);
    step_history(test, true, 1, 4);
    step_history(test, true, 0, five_count);
    step_history(test, false, 1, 4);
    step_history(test, false, 2, 3);
}

static void untick_then_tick_same_input_do_not_coalesce(ctest_t *test) {
    setup_screen(1, false, "r00");
    (void)flip_at(9, slot_item);
    (void)flip_at(9, slot_item);
    check_range(test, 0, 1);
    step_history(test, true, 0, 0);
    step_history(test, true, 0, 1);
    step_history(test, false, 0, 0);
    step_history(test, false, 0, 1);
}

static void tick_then_untick_same_input_do_not_coalesce(ctest_t *test) {
    setup_screen(0, false, "r00");
    (void)flip_at(10, slot_item);
    (void)flip_at(10, slot_item);
    check_range(test, 0, 0);
    step_history(test, true, 0, 1);
    step_history(test, true, 0, 0);
}

static void agent_write_forgets_undo(ctest_t *test) {
    setup_screen(five_count, false, "r00");
    (void)flip_at(1, slot_item);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    data_text("/picked/2", "x99");
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id));
    setup_screen(five_count, false, "r00");
    (void)flip_at(2, slot_item);
    data_array("/picked", 0);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id));
}

static void declared_length_array_refuses_cut_and_insert(ctest_t *test) {
    setup_screen(0, false, "r00");
    data_array("/picked", 10);
    data_text("/picked/0", "r00");
    data_text("/picked/1", "r01");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    JuiDataPlace first = {surface_id, (const uint8_t *)"/picked/0", 9, true};
    JuiScalar other = {jui_kind_string, false, {0, 0}, {(const uint8_t *)"z", 1}};
    CHECK_EQ_U64(test, jui_data_remove_at(&engine.data, &first), jui_data_invalid);
    CHECK_EQ_U64(test, jui_data_put_at(&engine.data, &first, &other), jui_data_invalid);
    CHECK_EQ_U64(test, flip_at(1, slot_item), 1);
    CHECK(test, entry_matches(0, "r00") && entry_matches(1, "r01"));
}

static void untick_marks_parent_list_binding(ctest_t *test) {
    setup_screen(five_count, false, "r00");
    set_binding(slot_other, "text", "/picked/1");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t other = node_for(slot_other);
    CHECK(test, !jui_component_dirty(&engine.tables, engine.frame.row[other]));
    (void)flip_at(1, slot_item);
    CHECK(test, jui_component_dirty(&engine.tables, engine.frame.row[other]));
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    other = node_for(slot_other);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, jui_component_dirty(&engine.tables, engine.frame.row[other]));
}

static void toggle_removes_first_middle_last(ctest_t *test) {
    const uint32_t targets[] = {0, 2, 4};
    for (uint32_t idx = 0; idx < 3; idx++) {
        char target[16];
        format_key(target, targets[idx], false);
        setup_screen(five_count, false, target);
        (void)flip_at(1 + idx, slot_item);
        check_without(test, five_count, false, targets[idx]);
        CHECK(test, jui_frame_undo(&engine, surface_id));
        jui_frame_enter(&engine);
        check_all(test, five_count, false);
        CHECK(test, jui_frame_redo(&engine, surface_id));
        jui_frame_enter(&engine);
        check_without(test, five_count, false, targets[idx]);
    }
}

static void pop_removes_last_and_forgets_undo(ctest_t *test) {
    setup_screen(small_count, false, "r00");
    set_binding(slot_owner, "max", "/last");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)flip_at(10, slot_item);
    (void)flip_at(10, slot_item);
    CHECK_EQ_U64(test, sdk_list_pop(node_for(slot_owner), jui_basic_slider_min, jui_basic_slider_max), 1);
    CHECK(test, jui_data_count(&engine.data, picked_node()) == 2 && entry_matches(0, "r01") && entry_matches(1, "r02"));
    uint32_t last = jui_data_find(&engine.data, jui_data_root(&engine.data, surface_id), (JuiBytes){(const uint8_t *)"/last", 5});
    CHECK_EQ_MEM(test, jui_data_text(&engine.data, last).bytes, jui_data_text(&engine.data, last).length, "r00", 3);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
}

static void single_record_removal_is_one_undo_step(ctest_t *test) {
    char target[16];
    format_key(target, first_index, false);
    setup_screen(short_count, false, target);
    CHECK_EQ_U64(test, flip_at(1, slot_item), 0);
    check_without(test, short_count, false, first_index);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_all(test, short_count, false);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_redo);
    CHECK(test, jui_frame_redo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_without(test, short_count, false, first_index);
}

static void undo_of_small_removal_and_add_keeps_count(ctest_t *test) {
    setup_screen(small_count, false, "r01");
    (void)flip_at(1, slot_item);
    check_without(test, small_count, false, 1);
    (void)flip_at(2, slot_other);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), small_count);
    CHECK(test, entry_matches(2, "extra"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_without(test, small_count, false, 1);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    jui_frame_enter(&engine);
    check_all(test, small_count, false);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_redo);
}

static void quiet_removal_preserves_history(ctest_t *test) {
    setup_screen(short_count, false, "r00");
    (void)flip_at(1, slot_other);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), short_count + 1);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    sdk_history_quiet(node_for(slot_owner));
    (void)flip_at(2, slot_item);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), short_count);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
}

static void refused_batch_increments_refused(ctest_t *test) {
    static char huge[jui_local_bytes + 64];
    memset(huge, 'x', sizeof huge - 1);
    huge[sizeof huge - 1] = 0;
    setup_screen(small_count, false, "r00");
    set_binding(slot_owner, "max", "/huge");
    JuiScalar scalar = {jui_kind_string, false, {0, 0}, {(const uint8_t *)huge, sizeof huge - 1}};
    CHECK_EQ_U64(test, jui_data_put(&engine.data, surface_id, (JuiBytes){(const uint8_t *)"/huge", 5}, &scalar), jui_data_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t refused = engine.frame.refused;
    sdk_list_push(node_for(slot_owner), jui_basic_slider_min, jui_basic_slider_max);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    check_all(test, small_count, false);
}

static void sparse_array_cut_and_insert(ctest_t *test) {
    setup_screen(0, false, "r00");
    data_array("/picked", 0);
    data_text("/picked/0", "a");
    data_text("/picked/2", "c");
    JuiDataPlace first = {surface_id, (const uint8_t *)"/picked/0", 9, true};
    CHECK_EQ_U64(test, jui_data_remove_at(&engine.data, &first), jui_data_ok);
    CHECK(test, jui_data_count(&engine.data, picked_node()) == 2 && entry_matches(1, "c"));
    RecordsDataWrite *write = begin_record(records_kind_data_write);
    write->value = records_value_string;
    write->flags = 1;
    write->path = tail_text("/picked/1");
    write->text = tail_text("b");
    (void)records_writer_finish(&writer);
    CHECK_EQ_U64(test, jui_frame_data_write(&engine, write), jui_apply_ok);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked_node()), 3);
    CHECK(test, entry_matches(1, "b") && entry_matches(2, "c"));
}

CTEST_SUITE("list_remove", {"max_long_keys_remove_first_middle_last", max_long_keys_remove_first_middle_last},
            {"half_full_store_keeps_every_other_key", half_full_store_keeps_every_other_key},
            {"full_store_remove_and_undo_are_atomic", full_store_remove_and_undo_are_atomic},
            {"two_unticks_same_input_do_not_coalesce", two_unticks_same_input_do_not_coalesce},
            {"untick_then_tick_same_input_do_not_coalesce", untick_then_tick_same_input_do_not_coalesce},
            {"tick_then_untick_same_input_do_not_coalesce", tick_then_untick_same_input_do_not_coalesce},
            {"agent_write_forgets_undo", agent_write_forgets_undo},
            {"declared_length_array_refuses_cut_and_insert", declared_length_array_refuses_cut_and_insert},
            {"untick_marks_parent_list_binding", untick_marks_parent_list_binding},
            {"toggle_removes_first_middle_last", toggle_removes_first_middle_last},
            {"pop_removes_last_and_forgets_undo", pop_removes_last_and_forgets_undo},
            {"single_record_removal_is_one_undo_step", single_record_removal_is_one_undo_step},
            {"undo_of_small_removal_and_add_keeps_count", undo_of_small_removal_and_add_keeps_count},
            {"quiet_removal_preserves_history", quiet_removal_preserves_history},
            {"refused_batch_increments_refused", refused_batch_increments_refused},
            {"sparse_array_cut_and_insert", sparse_array_cut_and_insert})
