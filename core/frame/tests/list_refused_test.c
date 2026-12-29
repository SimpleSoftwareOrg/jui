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
    slot_field = 2,
    slot_item_base = 3,
    item_count = 8,
    max_list = 16,
    max_steps = 32,
    random_chains = 200,
    random_steps = 16,
    buffer_bytes = 2048
};

typedef struct {
    uint8_t items[max_list];
    uint32_t count;
} ListModel;

typedef struct {
    ListModel states[max_steps + 1];
    uint32_t count;
    uint32_t done;
} ModelHistory;

static JuiEngine engine;
static ModelHistory model_history;
static _Alignas(8) uint8_t record_buf[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t sequence = 1;
static char path_buf[64];
static uint32_t rng_state;

static uint32_t next_rand(void) {
    rng_state = rng_state * 1103515245u + 12345u;
    return rng_state >> 16;
}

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

static void set_binding(uint32_t slot, const char *key, const char *path) {
    uint8_t program[256];
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    set_prop(slot, key, records_value_program, (JuiBytes){program, records_program_finish(&prog, program, sizeof program)});
}

static void data_write(const char *path, uint32_t kind, const char *text) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->value = kind;
    rec->path = tail_text(path);
    rec->text = text != 0 ? tail_text(text) : (RecordsSpan){0, 0};
    send_record();
}

static void setup_items(void) {
    uint32_t kids[item_count + 2];
    kids[0] = slot_owner;
    kids[1] = slot_field;
    add_component(slot_owner, "owner", "Slider");
    set_binding(slot_owner, "min", "/picked");
    add_component(slot_field, "field", "TextField");
    set_binding(slot_field, "value", "/note");
    for (uint32_t idx = 0; idx < item_count; idx++) {
        char name[12];
        char label[2];
        kids[idx + 2] = slot_item_base + idx;
        snprintf(name, sizeof name, "item%u", idx);
        snprintf(label, sizeof label, "%u", idx);
        add_component(slot_item_base + idx, name, "Text");
        set_prop(slot_item_base + idx, "text", records_value_string, (JuiBytes){(const uint8_t *)label, 1});
    }
    set_children(slot_root, kids, item_count + 2);
}

static void setup_screen(const uint8_t *initial, uint32_t count) {
    jui_engine_init(&engine);
    open_surface();
    add_component(slot_root, "root", "Column");
    setup_items();
    data_write("/note", records_value_string, "init");
    data_write("/picked", records_value_array, 0);
    for (uint32_t idx = 0; idx < count; idx++) {
        char label[2];
        label[0] = (char)('0' + initial[idx]);
        label[1] = 0;
        snprintf(path_buf, sizeof path_buf, "/picked/%u", idx);
        data_write(path_buf, records_value_string, label);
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

static bool list_equals(const ListModel *model) {
    uint32_t list = picked_node();
    if (list == jui_data_none || jui_data_count(&engine.data, list) != model->count) {
        return false;
    }
    for (uint32_t idx = 0; idx < model->count; idx++) {
        uint32_t item = jui_data_item(&engine.data, list, idx);
        JuiBytes text = jui_data_text(&engine.data, item);
        if (jui_data_kind(&engine.data, item) != jui_kind_string || text.length != 1 || text.bytes[0] != (uint8_t)('0' + model->items[idx])) {
            return false;
        }
    }
    return true;
}

static void model_toggle(ListModel *model, uint8_t value) {
    for (uint32_t idx = 0; idx < model->count; idx++) {
        if (model->items[idx] == value) {
            for (uint32_t next = idx + 1; next < model->count; next++) {
                model->items[next - 1] = model->items[next];
            }
            model->count--;
            return;
        }
    }
    if (model->count < max_list) {
        model->items[model->count] = value;
        model->count++;
    }
}

static void model_set(ListModel *model, const uint8_t *values, uint32_t count) {
    memcpy(model->items, values, count);
    model->count = count;
}

static void history_push(ModelHistory *hist, const ListModel *next) {
    hist->done++;
    hist->count = hist->done;
    hist->states[hist->done] = *next;
}

static void flip_item(uint32_t cause, uint8_t item) {
    engine.input_cause = cause;
    sdk_list_flip(node_for(slot_item_base + item), node_for(slot_owner), jui_basic_slider_min, jui_basic_text_text);
}

static void write_note(uint32_t cause, const char *text) {
    engine.input_cause = cause;
    sdk_scratch_clear();
    for (uint32_t idx = 0; text[idx] != 0; idx++) {
        (void)sdk_scratch_put((uint8_t)text[idx]);
    }
    sdk_write_text(node_for(slot_field), jui_basic_field_value, sdk_ref_scratch);
}

static bool note_equals(const char *expected) {
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, surface_id), (JuiBytes){(const uint8_t *)"/note", 5});
    JuiBytes got = jui_data_text(&engine.data, node);
    uint32_t want = (uint32_t)strlen(expected);
    return got.length == want && memcmp(got.bytes, expected, want) == 0;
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

static void play_steps_and_undo(ctest_t *test, const uint8_t *steps, uint32_t step_count) {
    static const uint8_t initial[] = {0, 1};
    memset(&model_history, 0, sizeof model_history);
    model_set(&model_history.states[0], initial, 2);
    setup_screen(initial, 2);
    for (uint32_t idx = 0; idx < step_count; idx++) {
        ListModel next = model_history.states[model_history.done];
        model_toggle(&next, steps[idx]);
        flip_item(10 + idx, steps[idx]);
        history_push(&model_history, &next);
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
    for (uint32_t idx = 0; idx < step_count; idx++) {
        CHECK(test, jui_frame_undo(&engine, surface_id));
        model_history.done--;
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
}

static void run_chain_full_store(ctest_t *test, const uint8_t *steps, uint32_t step_count, uint32_t must_stop_at) {
    play_steps_and_undo(test, steps, step_count);
    (void)fill_arena();
    bool stopped = false;
    for (uint32_t idx = 0; idx < step_count; idx++) {
        if (!jui_frame_redo(&engine, surface_id)) {
            CHECK(test, stopped);
            break;
        }
        if (list_equals(&model_history.states[idx + 1])) {
            CHECK(test, idx < must_stop_at);
            continue;
        }
        CHECK(test, list_equals(&model_history.states[idx]));
        CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
        stopped = true;
    }
    CHECK(test, stopped);
}

static void chain_five_ticks_and_unticks_in_full_store(ctest_t *test) {
    static const uint8_t steps[] = {5, 0, 3, 5, 3};
    run_chain_full_store(test, steps, 5, 5);
}

static void chain_seven_and_six_in_full_store(ctest_t *test) {
    static const uint8_t steps[] = {7, 7, 6, 0, 6};
    run_chain_full_store(test, steps, 5, 5);
}

static void case_one_full_store_stops_at_fifth_redo(ctest_t *test) {
    static const uint8_t steps[] = {0, 1, 4, 0, 2, 2};
    static const uint8_t expected_stop[] = {4, 0};
    ListModel stop_model = {0};
    model_set(&stop_model, expected_stop, 2);
    run_chain_full_store(test, steps, 6, 4);
    CHECK(test, list_equals(&stop_model));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
}

static void case_two_room_in_store_exact(ctest_t *test) {
    static const uint8_t initial[] = {0, 1};
    static const uint8_t steps[] = {0, 1, 4, 0, 2, 2};
    memset(&model_history, 0, sizeof model_history);
    model_set(&model_history.states[0], initial, 2);
    setup_screen(initial, 2);
    for (uint32_t idx = 0; idx < 6; idx++) {
        ListModel next = model_history.states[model_history.done];
        model_toggle(&next, steps[idx]);
        flip_item(20 + idx, steps[idx]);
        history_push(&model_history, &next);
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
    for (uint32_t idx = 0; idx < 6; idx++) {
        CHECK(test, jui_frame_undo(&engine, surface_id));
        model_history.done--;
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
    for (uint32_t idx = 0; idx < 6; idx++) {
        CHECK(test, jui_frame_redo(&engine, surface_id));
        model_history.done++;
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
}

static void case_three_refused_local_tick_then_untick(ctest_t *test) {
    static const uint8_t initial[] = {0, 1};
    static const uint8_t after_untick[] = {1};
    ListModel start = {0};
    ListModel unticked = {0};
    model_set(&start, initial, 2);
    model_set(&unticked, after_untick, 1);
    setup_screen(initial, 2);
    (void)fill_arena();
    uint32_t before_refused = engine.frame.refused;
    flip_item(30, 5);
    CHECK(test, engine.frame.refused > before_refused);
    CHECK(test, list_equals(&start));
    flip_item(31, 0);
    CHECK(test, list_equals(&unticked));
    if (jui_frame_undo(&engine, surface_id)) {
        CHECK(test, list_equals(&start) || list_equals(&unticked));
    }
    if (jui_frame_undo(&engine, surface_id)) {
        CHECK(test, list_equals(&start) || list_equals(&unticked));
    }
}

static bool play_random_flip(ctest_t *test, ModelHistory *hist, uint32_t step) {
    uint8_t item = (uint8_t)(next_rand() % item_count);
    ListModel next = hist->states[hist->done];
    uint32_t refused = engine.frame.refused;
    flip_item(100 + step, item);
    if (engine.frame.refused == refused) {
        model_toggle(&next, item);
    }
    history_push(hist, &next);
    CHECK(test, list_equals(&hist->states[hist->done]));
    return true;
}

static void play_random_steps(ctest_t *test, ModelHistory *hist, uint32_t seed) {
    rng_state = seed;
    for (uint32_t step = 0; step < random_steps; step++) {
        uint32_t pick = next_rand() % 10;
        if (pick < 6 && play_random_flip(test, hist, step)) {
            continue;
        }
        bool undo = pick < 8;
        ListModel prior = hist->states[hist->done];
        uint32_t refused = engine.frame.refused;
        if (!(undo ? jui_frame_undo(&engine, surface_id) : jui_frame_redo(&engine, surface_id))) {
            continue;
        }
        if (engine.frame.refused > refused) {
            CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
            CHECK(test, list_equals(&prior));
            break;
        }
        hist->done = undo ? hist->done - 1 : hist->done + 1;
        CHECK(test, list_equals(&hist->states[hist->done]));
    }
}

static void check_random_chain(ctest_t *test, uint32_t seed) {
    static const uint8_t initial[] = {0, 1};
    memset(&model_history, 0, sizeof model_history);
    model_set(&model_history.states[0], initial, 2);
    setup_screen(initial, 2);
    if ((seed & 1u) != 0) {
        (void)fill_arena();
        play_random_steps(test, &model_history, seed);
        return;
    }
    rng_state = seed;
    uint32_t writes = 2 + (next_rand() % 6);
    for (uint32_t step = 0; step < writes; step++) {
        uint8_t item = (uint8_t)(next_rand() % item_count);
        ListModel next = model_history.states[model_history.done];
        model_toggle(&next, item);
        flip_item(200 + step, item);
        history_push(&model_history, &next);
        CHECK(test, list_equals(&model_history.states[model_history.done]));
    }
    uint32_t undos = 1 + (next_rand() % writes);
    for (uint32_t step = 0; step < undos; step++) {
        CHECK(test, jui_frame_undo(&engine, surface_id));
        model_history.done--;
    }
    (void)fill_arena();
    play_random_steps(test, &model_history, seed + 1u);
}

static void case_four_random_chains_in_full_store(ctest_t *test) {
    for (uint32_t chain = 0; chain < random_chains; chain++) {
        check_random_chain(test, 1000u + chain * 7919u);
    }
}

static void case_five_refused_text_redo_keeps_steps(ctest_t *test) {
    static const uint8_t initial[] = {0, 1};
    setup_screen(initial, 2);
    write_note(40, "alpha");
    write_note(41, "bravo");
    CHECK(test, jui_frame_undo(&engine, surface_id) && note_equals("alpha"));
    CHECK(test, jui_frame_undo(&engine, surface_id) && note_equals("init"));
    (void)fill_arena();
    uint32_t refused = engine.frame.refused;
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, engine.frame.refused > refused);
    CHECK(test, note_equals("init"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), jui_history_can_undo | jui_history_can_redo);
}

static void case_six_joined_press_refused_in_middle(ctest_t *test) {
    static const uint8_t initial[] = {0, 1};
    ListModel start = {0};
    model_set(&start, initial, 2);
    setup_screen(initial, 2);
    write_note(50, "first");
    sdk_history_join(node_for(slot_owner));
    flip_item(50, 2);
    sdk_history_join(node_for(slot_owner));
    flip_item(50, 3);
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, list_equals(&start) && note_equals("init"));
    (void)fill_arena();
    uint32_t refused = engine.frame.refused;
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, engine.frame.refused > refused);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, surface_id), 0);
    CHECK(test, !jui_frame_undo(&engine, surface_id) && !jui_frame_redo(&engine, surface_id));
    CHECK(test, list_equals(&start));
}

static void cut_missing_item_is_invalid(ctest_t *test) {
    static const uint8_t initial[] = {0, 1};
    setup_screen(initial, 2);
    JuiDataPlace missing = {surface_id, (const uint8_t *)"/picked/5", 9, true};
    CHECK_EQ_U64(test, jui_data_remove_at(&engine.data, &missing), jui_data_invalid);
    JuiDataPlace plain = {surface_id, (const uint8_t *)"/picked/5", 9, false};
    CHECK_EQ_U64(test, jui_data_remove_at(&engine.data, &plain), jui_data_unchanged);
}

CTEST_SUITE("list_refused",
            {"chain_five_ticks_and_unticks_in_full_store", chain_five_ticks_and_unticks_in_full_store},
            {"chain_seven_and_six_in_full_store", chain_seven_and_six_in_full_store},
            {"case_one_full_store_stops_at_fifth_redo", case_one_full_store_stops_at_fifth_redo},
            {"case_two_room_in_store_exact", case_two_room_in_store_exact},
            {"case_three_refused_local_tick_then_untick", case_three_refused_local_tick_then_untick},
            {"case_four_random_chains_in_full_store", case_four_random_chains_in_full_store},
            {"case_five_refused_text_redo_keeps_steps", case_five_refused_text_redo_keeps_steps},
            {"case_six_joined_press_refused_in_middle", case_six_joined_press_refused_in_middle},
            {"cut_missing_item_is_invalid", cut_missing_item_is_invalid})
