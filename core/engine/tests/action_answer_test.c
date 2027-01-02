#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_part,
    answer_catalog = 1,
    answer_hash = 0x5eed0007,
    part_size = 60,
    middle = 20,
    key_right = records_key_named_base + records_named_arrow_right,
    action_key = 0,
    unasked = 7,
    program_bytes = 192,
    record_bytes = 512,
    frame_us = 16000,
    news_us = 100000,
    settled_us = 400000
};

static JuiEngine engine;
static RecordsProgramWriter program_writer;
static uint32_t answer;
static bool scoped;

static SdkSize part_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(part_size, part_size) : 0;
}

static void part_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_field);
    sdk_focus(node, point, size);
    if (scoped) {
        sdk_focus_scope(node, 1);
    }
}

static uint32_t part_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if ((kind == sdk_event_release && argument != 0) || (kind == sdk_event_key && argument == sdk_key_right)) {
        answer = sdk_action(node, action_key);
    }
    return 1;
}

static const SdkComponent components[] = {{0, part_measure, part_paint, part_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = answer_hash, .component_count = 1, .components = components};

static void op_text(uint32_t operation, JuiBytes text) {
    records_program_text(&program_writer, operation, text.bytes, text.length);
}

static void add_action(void) {
    static _Alignas(8) uint8_t bytes[record_bytes];
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    op_text(records_op_string, (JuiBytes){(const uint8_t *)"name", 4});
    op_text(records_op_string, (JuiBytes){(const uint8_t *)"go", 2});
    op_text(records_op_string, (JuiBytes){(const uint8_t *)"context", 7});
    op_text(records_op_string, (JuiBytes){(const uint8_t *)"value", 5});
    op_text(records_op_path, (JuiBytes){(const uint8_t *)"/value", 6});
    records_program_emit(&program_writer, records_op_object, 1, 0);
    records_program_emit(&program_writer, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, bytes, sizeof bytes, 0);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = slot_part;
    record->key = action_key;
    record->value = records_value_program;
    record->flags |= records_property_event;
    record->text = records_writer_tail(&writer, program, length);
    kit_raw(&engine, bytes, records_writer_finish(&writer));
}

static void draw_at(uint64_t time) {
    kit_tick(&engine, time);
    jui_engine_frame(&engine);
}

static void screen(bool acts) {
    static const uint32_t root[] = {slot_part};
    scoped = false;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, answer_catalog, "https://example.org/answer.json", answer_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_part, answer_catalog, 0);
    kit_data_text(&engine, "/value", "old");
    if (acts) {
        add_action();
    }
    (void)jui_engine_register(&engine, &package);
    draw_at(settled_us);
    draw_at(2 * settled_us);
}

static uint32_t answered(uint64_t after) {
    kit_data_text(&engine, "/value", "new");
    draw_at(engine.clock + frame_us);
    uint64_t time = engine.clock + after;
    draw_at(time);
    answer = unasked;
    jui_engine_outbox_clear(&engine);
    kit_click_at(&engine, (KitPlace){middle, middle, time});
    return answer;
}

static uint32_t actions(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < outbox.length;) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        count += header.kind == records_kind_action ? 1 : 0;
        offset += header.length;
    }
    return count;
}

static void a_value_that_has_just_changed_holds_the_action_back(ctest_t *test) {
    screen(true);
    CHECK_EQ_U64(test, answered(news_us), 0);
    CHECK_EQ_U64(test, actions(), 0);
}

static void a_settled_value_lets_the_action_go(ctest_t *test) {
    screen(true);
    CHECK_EQ_U64(test, answered(settled_us), 1);
    CHECK_EQ_U64(test, actions(), 1);
}

static void a_component_without_an_action_is_not_held_back(ctest_t *test) {
    screen(false);
    CHECK_EQ_U64(test, answered(news_us), 1);
    CHECK_EQ_U64(test, actions(), 0);
}

static uint32_t answered_to_key(void) {
    answer = unasked;
    jui_engine_outbox_clear(&engine);
    kit_key(&engine, key_right, 0);
    draw_at(engine.clock + frame_us);
    return answer;
}

static void the_first_key_on_a_ring_nobody_saw_holds_the_action_back(ctest_t *test) {
    screen(true);
    scoped = true;
    draw_at(engine.clock + settled_us);
    CHECK_EQ_U64(test, answered_to_key(), 0);
    CHECK_EQ_U64(test, actions(), 0);
    CHECK_EQ_U64(test, answered_to_key(), 1);
    CHECK_EQ_U64(test, actions(), 1);
}

CTEST_SUITE("action_answer",
            { "a_value_that_has_just_changed_holds_the_action_back", a_value_that_has_just_changed_holds_the_action_back },
            { "a_settled_value_lets_the_action_go", a_settled_value_lets_the_action_go },
            { "a_component_without_an_action_is_not_held_back", a_component_without_an_action_is_not_held_back },
            { "the_first_key_on_a_ring_nobody_saw_holds_the_action_back", the_first_key_on_a_ring_nobody_saw_holds_the_action_back })
