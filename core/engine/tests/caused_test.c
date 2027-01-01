#include "core/frame/identity.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_send,
    slot_held,
    catalog = 1,
    held_hash = 0x4e1d,
    held_side = 60,
    held_action = 0,
    width = 360,
    height = 460,
    program_bytes = 256,
    key_enter = records_key_named_base,
    before_long = 100000
};

static JuiEngine engine;

static SdkSize held_measure(SdkNode node, SdkSize max) {
    (void)node;
    return max > 0 ? sdk_size(held_side, held_side) : 0;
}

static void held_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_card);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
}

static uint32_t held_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)argument;
    return kind == sdk_event_context ? sdk_action(node, held_action) : 0;
}

static const SdkComponent components[] = {{0, held_measure, held_paint, held_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = held_hash, .component_count = 1, .components = components};

static void held_action_put(void) {
    static RecordsProgramWriter writer;
    static uint8_t bytes[program_bytes];
    records_program_reset(&writer);
    records_program_text(&writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&writer, records_op_string, (const uint8_t *)"held", 4);
    records_program_emit(&writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&writer, bytes, sizeof bytes);
    kit_slot_program(&engine, slot_held, held_action, (JuiBytes){bytes, length});
}

static void page(void) {
    static const uint32_t root[] = {slot_send, slot_held};
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    kit_create(&engine);
    kit_catalog(&engine, catalog, "https://example.org/held.json", held_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 2);
    kit_component(&engine, slot_send, "send", "Button");
    kit_action(&engine, slot_send, "send", "/form");
    kit_typed(&engine, slot_held, catalog, 0);
    held_action_put();
    (void)jui_engine_register(&engine, &package);
    kit_tick(&engine, jui_shown_us);
    jui_engine_frame(&engine);
}

static KitPlace middle_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    KitPlace place = {sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2,
                      sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2, engine.clock + jui_shown_us};
    return place;
}

static void frames_pass(void) {
    kit_tick(&engine, engine.clock + jui_shown_us);
    jui_engine_frame(&engine);
}

static bool acted_by(uint32_t slot, uint32_t input) {
    frames_pass();
    JuiBytes outbox = jui_engine_outbox(&engine);
    bool one = outbox.length > 0 && records_check(outbox.bytes, outbox.length) == outbox.length;
    const RecordsAction *action = (const void *)outbox.bytes;
    bool caused = one && action->header.kind == records_kind_action && action->component == slot && action->input == input;
    jui_engine_outbox_clear(&engine);
    return caused;
}

static void a_press_has_the_number_of_the_finger_that_lifts(ctest_t *test) {
    page();
    KitPlace place = middle_of(slot_send);
    kit_touch_at(&engine, records_pointer_down, place);
    frames_pass();
    uint32_t last = engine.input_cause;
    place.time += before_long;
    kit_touch_at(&engine, records_pointer_up, place);
    CHECK(test, acted_by(slot_send, last + 1));
}

static void a_long_press_has_the_number_of_the_finger_that_stays(ctest_t *test) {
    page();
    KitPlace place = middle_of(slot_held);
    kit_touch_at(&engine, records_pointer_down, place);
    frames_pass();
    uint32_t last = engine.input_cause;
    place.time += jui_long_press_us;
    kit_touch_at(&engine, records_pointer_move, place);
    CHECK(test, acted_by(slot_held, last + 1));
    place.time += before_long;
    kit_touch_at(&engine, records_pointer_up, place);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void a_key_has_its_own_number(ctest_t *test) {
    page();
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    frames_pass();
    uint32_t last = engine.input_cause;
    kit_key(&engine, key_enter, 0);
    CHECK(test, acted_by(slot_send, last + 1));
}

static void an_act_of_a_screen_reader_has_its_own_number(ctest_t *test) {
    page();
    uint32_t last = engine.input_cause;
    kit_a11y(&engine, jui_frame_identity(&engine.frame, kit_node_of(&engine, slot_send)), records_a11y_activate);
    CHECK(test, acted_by(slot_send, last + 1));
    last = engine.input_cause;
    kit_a11y(&engine, jui_frame_identity(&engine.frame, kit_node_of(&engine, slot_held)), records_a11y_long_press);
    CHECK(test, acted_by(slot_held, last + 1));
}

static void an_action_says_what_of_the_agent_the_page_had_seen(ctest_t *test) {
    page();
    uint32_t before = engine.input_cause;
    kit_data_number(&engine, "/form", 1);
    frames_pass();
    KitPlace place = middle_of(slot_send);
    kit_click_at(&engine, place);
    const RecordsAction *action = (const void *)jui_engine_outbox(&engine).bytes;
    CHECK(test, jui_engine_outbox(&engine).length > 0);
    CHECK_EQ_U64(test, action->seen, before + 1);
    CHECK(test, action->input > action->seen);
}

static JuiApplyStatus hello_of_the_host(void) {
    static _Alignas(8) uint8_t bytes[sizeof(RecordsHello)];
    RecordsWriter writer;
    records_writer_open(&writer, bytes, sizeof bytes, 1);
    RecordsHello *hello = records_writer_start(&writer, records_kind_hello, 0);
    hello->layout_hash = records_layout_hash;
    hello->version = records_format;
    hello->role = records_role_platform;
    return kit_raw(&engine, bytes, records_writer_finish(&writer));
}

static void only_the_records_of_the_protocol_count_as_seen(ctest_t *test) {
    page();
    kit_data_number(&engine, "/form", 1);
    uint32_t seen = engine.protocol_sequence;
    CHECK(test, seen > 1);
    CHECK_EQ_U64(test, hello_of_the_host(), jui_apply_ok);
    CHECK_EQ_U64(test, engine.protocol_sequence, seen);
    CHECK_EQ_U64(test, kit_act_lost(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, engine.protocol_sequence, seen);
    frames_pass();
    kit_click_at(&engine, middle_of(slot_send));
    const RecordsAction *action = (const void *)jui_engine_outbox(&engine).bytes;
    CHECK(test, jui_engine_outbox(&engine).length > 0);
    CHECK_EQ_U64(test, action->seen, seen);
}

CTEST_SUITE("caused",
            {"only_the_records_of_the_protocol_count_as_seen", only_the_records_of_the_protocol_count_as_seen},
            {"a_press_has_the_number_of_the_finger_that_lifts", a_press_has_the_number_of_the_finger_that_lifts},
            {"a_long_press_has_the_number_of_the_finger_that_stays", a_long_press_has_the_number_of_the_finger_that_stays},
            {"a_key_has_its_own_number", a_key_has_its_own_number},
            {"an_act_of_a_screen_reader_has_its_own_number", an_act_of_a_screen_reader_has_its_own_number},
            {"an_action_says_what_of_the_agent_the_page_had_seen", an_action_says_what_of_the_agent_the_page_had_seen})
