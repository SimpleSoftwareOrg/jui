#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"

enum {
    surface_id = 0,
    slot_root = 0,
    slot_first = 1,
    slot_second = 2,
    slot_owner = 3,
    slot_item_base = 4,
    item_count = 4,
    buffer_bytes = 2048,
    big_text_bytes = 4200,
    mid_text_bytes = 3000,
    small_text_bytes = 3500
};

static JuiEngine engine;
static _Alignas(8) uint8_t record_buf[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t sequence = 1;
static char big_buf[big_text_bytes + 1];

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

static void set_binding(uint32_t slot, const char *key, const char *path) {
    uint8_t program[256];
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    RecordsProperty *rec = begin_record(records_kind_property);
    rec->component = slot;
    rec->key = RECORDS_NONE;
    rec->value = records_value_program;
    rec->key_name = tail_text(key);
    rec->text = tail_bytes(program, records_program_finish(&prog, program, sizeof program));
    send_record();
}

static void set_text_prop(uint32_t slot, const char *key, const char *value) {
    RecordsProperty *rec = begin_record(records_kind_property);
    rec->component = slot;
    rec->key = RECORDS_NONE;
    rec->value = records_value_string;
    rec->key_name = tail_text(key);
    rec->text = tail_text(value);
    send_record();
}

static void data_text(const char *path, const char *value) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->surface = surface_id;
    rec->value = records_value_string;
    rec->path = tail_text(path);
    rec->text = tail_text(value);
    send_record();
}

static void data_array(const char *path) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->surface = surface_id;
    rec->value = records_value_array;
    rec->path = tail_text(path);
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

static void open_surface(void) {
    jui_engine_init(&engine);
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

static void add_tree(void) {
    add_component(slot_root, "root", "Column");
    add_component(slot_first, "first", "TextField");
    add_component(slot_second, "second", "TextField");
    add_component(slot_owner, "owner", "Slider");
    for (uint32_t i = 0; i < item_count; i++) {
        char name[8];
        snprintf(name, sizeof name, "item%u", i);
        add_component(slot_item_base + i, name, "Text");
    }
    uint32_t kids[7] = {slot_first, slot_second, slot_owner, slot_item_base, slot_item_base + 1, slot_item_base + 2, slot_item_base + 3};
    RecordsChildren *children = begin_record(records_kind_children);
    children->component = slot_root;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = 7;
    children->key_name = tail_text("children");
    children->list = tail_bytes(kids, sizeof kids);
    send_record();
}

static void setup_fields(void) {
    open_surface();
    add_tree();
    set_binding(slot_first, "value", "/a");
    set_binding(slot_second, "value", "/b");
    set_binding(slot_owner, "min", "/picked");
    set_binding(slot_owner, "value", "/obj");
    set_binding(slot_owner, "max", "/src");
    for (uint32_t i = 0; i < item_count; i++) {
        char text[8];
        snprintf(text, sizeof text, "r%u", i);
        set_text_prop(slot_item_base + i, "text", text);
    }
    data_text("/a", "old-a");
    data_text("/b", "old-b");
    data_text("/obj/child", "keep");
    data_array("/picked");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static uint32_t node_for(uint32_t slot) {
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == slot) {
            return i;
        }
    }
    return sdk_node_none;
}

static void put_scratch(const char *text) {
    sdk_scratch_clear();
    for (uint32_t i = 0; text[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)text[i]);
    }
}

static void write_path(uint32_t slot, uint32_t prop, const char *text) {
    put_scratch(text);
    sdk_write_text(node_for(slot), prop, sdk_ref_scratch);
}

static bool text_is(const char *path, const char *expected) {
    uint32_t root = jui_data_root(&engine.data, surface_id);
    uint32_t node = jui_data_find(&engine.data, root, (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    if (node == jui_data_none || jui_data_kind(&engine.data, node) != jui_kind_string) {
        return false;
    }
    JuiBytes got = jui_data_text(&engine.data, node);
    uint32_t want = (uint32_t)strlen(expected);
    return got.length == want && memcmp(got.bytes, expected, want) == 0;
}

static void set_raw(const char *path, char fill, uint32_t length) {
    memset(big_buf, fill, length);
    big_buf[length] = 0;
    JuiScalar scalar = {jui_kind_string, false, {0, 0}, {(const uint8_t *)big_buf, length}};
    (void)jui_data_put(&engine.data, surface_id, (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)}, &scalar);
}

static void put_big(uint32_t slot, uint32_t prop, char fill, uint32_t length) {
    set_raw("/src", fill, length);
    sdk_write_to(node_for(slot_owner), node_for(slot), prop, jui_basic_slider_max);
}

static void two_writes_different_paths_join_into_one_step(ctest_t *test) {
    setup_fields();
    engine.input_cause = 10;
    write_path(slot_first, jui_basic_field_value, "new-a");
    sdk_history_join(node_for(slot_first));
    write_path(slot_second, jui_basic_field_value, "new-b");
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "new-b"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_redo);
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "new-b"));
}

static void history_step_between_joined_writes_splits(ctest_t *test) {
    setup_fields();
    engine.input_cause = 11;
    write_path(slot_first, jui_basic_field_value, "new-a");
    sdk_history_step(node_for(slot_first));
    sdk_history_join(node_for(slot_first));
    write_path(slot_second, jui_basic_field_value, "new-b");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
}

static void two_inputs_with_join_stay_two_steps(ctest_t *test) {
    setup_fields();
    engine.input_cause = 12;
    write_path(slot_first, jui_basic_field_value, "new-a");
    engine.input_cause = 13;
    sdk_history_join(node_for(slot_first));
    write_path(slot_second, jui_basic_field_value, "new-b");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
}

static void unjoined_writes_stay_two_steps(ctest_t *test) {
    setup_fields();
    engine.input_cause = 14;
    write_path(slot_first, jui_basic_field_value, "new-a");
    write_path(slot_second, jui_basic_field_value, "new-b");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
}

static void plain_write_after_a_join_is_a_step_of_its_own(ctest_t *test) {
    setup_fields();
    engine.input_cause = 22;
    write_path(slot_first, jui_basic_field_value, "new-a");
    sdk_history_join(node_for(slot_first));
    write_path(slot_second, jui_basic_field_value, "new-b");
    write_path(slot_first, jui_basic_field_value, "last-a");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "new-b"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "new-b"));
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, text_is("/a", "last-a") && text_is("/b", "new-b"));
}

static void third_write_joins_a_joined_step(ctest_t *test) {
    setup_fields();
    engine.input_cause = 23;
    write_path(slot_first, jui_basic_field_value, "new-a");
    sdk_history_join(node_for(slot_first));
    write_path(slot_second, jui_basic_field_value, "new-b");
    sdk_history_join(node_for(slot_first));
    write_path(slot_first, jui_basic_field_value, "last-a");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, text_is("/a", "last-a") && text_is("/b", "new-b"));
}

static void overflow_keeps_neither_write(ctest_t *test) {
    setup_fields();
    set_raw("/a", 'x', big_text_bytes);
    set_raw("/b", 'y', big_text_bytes);
    engine.input_cause = 15;
    put_big(slot_first, jui_basic_field_value, 'a', big_text_bytes);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo);
    sdk_history_join(node_for(slot_first));
    put_big(slot_second, jui_basic_field_value, 'b', big_text_bytes);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id));
    sdk_history_join(node_for(slot_first));
    write_path(slot_first, jui_basic_field_value, "after");
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id));
}

static void overflow_drops_oldest_when_joined_fits(ctest_t *test) {
    setup_fields();
    engine.input_cause = 16;
    put_big(slot_first, jui_basic_field_value, 'o', mid_text_bytes);
    engine.input_cause = 17;
    put_big(slot_first, jui_basic_field_value, 'a', mid_text_bytes);
    sdk_history_join(node_for(slot_first));
    put_big(slot_second, jui_basic_field_value, 'b', small_text_bytes);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    uint32_t node_a = jui_data_find(&engine.data, jui_data_root(&engine.data, surface_id), (JuiBytes){(const uint8_t *)"/a", 2});
    CHECK(test, jui_data_text(&engine.data, node_a).length == mid_text_bytes && jui_data_text(&engine.data, node_a).bytes[0] == 'o');
    CHECK(test, text_is("/b", "old-b"));
    CHECK(test, !jui_frame_undo(&engine, surface_id));
}

static void object_before_joined_keeps_neither(ctest_t *test) {
    setup_fields();
    engine.input_cause = 18;
    write_path(slot_first, jui_basic_field_value, "new-a");
    sdk_history_join(node_for(slot_first));
    write_path(slot_owner, jui_basic_slider_value, "flat");
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id));
}

static void join_flag_clears_on_callback_close(ctest_t *test) {
    setup_fields();
    engine.input_cause = 19;
    write_path(slot_first, jui_basic_field_value, "new-a");
    JuiEngine *outer = jui_frame_call_open(&engine);
    sdk_history_join(node_for(slot_first));
    jui_frame_call_close(outer);
    jui_frame_enter(&engine);
    write_path(slot_second, jui_basic_field_value, "new-b");
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "new-a") && text_is("/b", "old-b"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, text_is("/a", "old-a") && text_is("/b", "old-b"));
}

static void flip_item(uint32_t index) {
    sdk_list_flip(node_for(slot_item_base + index), node_for(slot_owner), jui_basic_slider_min, jui_basic_text_text);
}

static bool picked_is(const char *const *want, uint32_t count) {
    uint32_t root = jui_data_root(&engine.data, surface_id);
    uint32_t list = jui_data_find(&engine.data, root, (JuiBytes){(const uint8_t *)"/picked", 7});
    if (list == jui_data_none || jui_data_count(&engine.data, list) != count) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t item = jui_data_item(&engine.data, list, i);
        JuiBytes got = jui_data_text(&engine.data, item);
        uint32_t len = (uint32_t)strlen(want[i]);
        if (got.length != len || memcmp(got.bytes, want[i], len) != 0) {
            return false;
        }
    }
    return true;
}

static void check_step(ctest_t *test, bool undo, const char *const *want, uint32_t count) {
    CHECK(test, undo ? jui_frame_undo(&engine, surface_id) : jui_frame_redo(&engine, surface_id));
    CHECK(test, picked_is(want, count));
}

static void joined_list_adds_and_removes_keep_order(ctest_t *test) {
    static const char *const all[] = {"r0", "r1", "r2", "r3"};
    static const char *const kept[] = {"r1", "r3"};
    setup_fields();
    engine.input_cause = 20;
    flip_item(0);
    for (uint32_t i = 1; i < 4; i++) {
        sdk_history_join(node_for(slot_owner));
        flip_item(i);
    }
    CHECK(test, picked_is(all, 4));
    check_step(test, true, all, 0);
    check_step(test, false, all, 4);
    engine.input_cause = 21;
    flip_item(0);
    sdk_history_join(node_for(slot_owner));
    flip_item(2);
    CHECK(test, picked_is(kept, 2));
    check_step(test, true, all, 4);
    check_step(test, false, kept, 2);
}

CTEST_SUITE("history_join",
            {"two_writes_different_paths_join_into_one_step", two_writes_different_paths_join_into_one_step},
            {"history_step_between_joined_writes_splits", history_step_between_joined_writes_splits},
            {"two_inputs_with_join_stay_two_steps", two_inputs_with_join_stay_two_steps},
            {"unjoined_writes_stay_two_steps", unjoined_writes_stay_two_steps},
            {"plain_write_after_a_join_is_a_step_of_its_own", plain_write_after_a_join_is_a_step_of_its_own},
            {"third_write_joins_a_joined_step", third_write_joins_a_joined_step},
            {"overflow_keeps_neither_write", overflow_keeps_neither_write},
            {"overflow_drops_oldest_when_joined_fits", overflow_drops_oldest_when_joined_fits},
            {"object_before_joined_keeps_neither", object_before_joined_keeps_neither},
            {"join_flag_clears_on_callback_close", join_flag_clears_on_callback_close},
            {"joined_list_adds_and_removes_keep_order", joined_list_adds_and_removes_keep_order})
