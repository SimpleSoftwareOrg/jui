#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_add,
    account_catalog = 1,
    nav_catalog = 2,
    basic_hash = 0x5eed,
    account_hash = 0xacc,
    counter_start = 10,
    step_size = 5,
    looked_up_step = 2,
    program_bytes = 1024,
    answer_bytes = 512,
    emails = 10,
    most_numbers = 176
};

enum {
    text_increment,
    text_path,
    text_step,
    text_count
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program[program_bytes];
static uint8_t long_program[24576];
static _Alignas(8) uint8_t answer[answer_bytes];
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char *const texts[] = {"incrementCounter", "path", "step"};

static uint32_t increment(SdkNode node) {
    uint32_t counter = sdk_argument_path(text_path);
    sdk_write_number(node, counter, sdk_number(node, counter) + sdk_number(node, sdk_argument(text_step)));
    return 1;
}

static SdkSize box_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none ? max : 0;
}

static void box_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
}

static const SdkFunction functions[] = {{text_increment, increment}};
static const SdkComponent boxes[] = {{0, box_measure, box_paint, 0, 0}};
static const SdkPackage counter = {.abi_hash = sdk_abi_hash, .catalog_hash = basic_hash, .function_count = 1, .functions = functions,
                                   .text_count = text_count, .texts = texts};
static const SdkPackage boxed = {.abi_hash = sdk_abi_hash, .catalog_hash = basic_hash, .component_count = 1, .components = boxes,
                                 .function_count = 1, .functions = functions, .text_count = text_count, .texts = texts};

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void lookup_ops(void) {
    text_op(records_op_string, "accountId");
    text_op(records_op_string, "acc-123");
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "lookupAccount");
    records_program_resolve(&writer, account_catalog, RECORDS_NONE);
}

static JuiBytes increment_program(bool looked_up) {
    records_program_reset(&writer);
    text_op(records_op_string, "functionCall");
    text_op(records_op_string, "path");
    text_op(records_op_string, "/counter");
    text_op(records_op_string, "step");
    if (looked_up) {
        lookup_ops();
    } else {
        records_program_number(&writer, step_size);
    }
    records_program_emit(&writer, records_op_object, 2, 0);
    text_op(records_op_call, "incrementCounter");
    records_program_resolve(&writer, 0, RECORDS_NONE);
    records_program_emit(&writer, records_op_object, 1, 0);
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    return bytes;
}

static void screen(bool looked_up) {
    static const uint32_t root[] = {slot_add};
    static const KitListed basic = {basic_hash, 0, 0};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_listed_catalog(&engine, 0, basic_id, basic);
    kit_catalog(&engine, account_catalog, "https://example.com/catalogs/account/v1/catalog.json", account_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_component(&engine, slot_add, "add", "Button");
    kit_program(&engine, slot_add, "action", increment_program(looked_up));
    kit_data_number(&engine, "/counter", counter_start);
}

static void press(void) {
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    uint32_t node = kit_node_of(&engine, slot_add);
    kit_click(&engine, sdk_left(engine.frame.point[node]) + 2, sdk_top(engine.frame.point[node]) + 2);
    jui_engine_frame(&engine);
}

static int64_t counted(void) {
    JuiBytes path = {(const uint8_t *)"/counter", sizeof "/counter" - 1};
    return jui_data_number(&engine.data, jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path)).mantissa;
}

static uint32_t sent(uint32_t kind) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    RecordsHeader header;
    for (uint32_t offset = 0; offset + sizeof header <= outbox.length; offset += header.length) {
        memcpy(&header, outbox.bytes + offset, sizeof header);
        found += header.kind == kind ? 1 : 0;
        offset += header.length == 0 ? outbox.length : 0;
    }
    return found;
}

static void settle(uint32_t code, bool valued) {
    RecordsWriter records;
    uint8_t value[records_program_header_bytes + records_size_op + sizeof(double)];
    records_program_reset(&writer);
    records_program_number(&writer, looked_up_step);
    uint32_t length = valued ? records_program_finish(&writer, value, sizeof value) : 0;
    records_writer_open(&records, answer, sizeof answer, 1);
    RecordsFunctionResult *record = records_writer_start(&records, records_kind_function_result, 0);
    record->code = code;
    record->call_id = records_writer_tail(&records, "r1", 2);
    record->value = records_writer_tail(&records, value, length);
    record->message = records_writer_tail(&records, "Account lookup failed", code != 0 ? 21 : 0);
    kit_raw(&engine, answer, records_writer_finish(&records));
}

static void a_basic_call_runs_the_package_that_declares_it(ctest_t *test) {
    screen(false);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &counter), jui_package_ok);
    CHECK(test, engine.packages[0] == &counter);
    press();
    CHECK_EQ_U64(test, counted(), counter_start + step_size);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void a_package_with_components_never_binds_to_basic(ctest_t *test) {
    screen(false);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &boxed), jui_package_catalog);
    press();
    CHECK_EQ_U64(test, counted(), counter_start);
}

static void an_undeclared_call_goes_to_the_agent(ctest_t *test) {
    screen(false);
    press();
    CHECK_EQ_U64(test, counted(), counter_start);
    CHECK_EQ_U64(test, sent(records_kind_agent_call), 1);
}

static void a_listed_function_stays_local_before_its_package(ctest_t *test) {
    static const KitListed listed = {basic_hash, "incrementCounter\0", sizeof "incrementCounter"};
    screen(false);
    kit_listed_catalog(&engine, 0, basic_id, listed);
    press();
    CHECK_EQ_U64(test, counted(), counter_start);
    CHECK_EQ_U64(test, sent(records_kind_agent_call), 0);
    CHECK_EQ_U64(test, engine.routing.names.count, 1);
    kit_listed_catalog(&engine, 0, basic_id, (KitListed){basic_hash, 0, 0});
    CHECK_EQ_U64(test, engine.routing.names.count, 0);
}

static void unended_function_names_are_malformed(ctest_t *test) {
    static const KitListed unended = {basic_hash, "incrementCounter", sizeof "incrementCounter" - 1};
    screen(false);
    CHECK_EQ_U64(test, kit_listed_catalog(&engine, nav_catalog, "https://example.org/nav.json", unended), jui_apply_malformed);
}

static void a_pending_argument_holds_the_call(ctest_t *test) {
    screen(true);
    (void)jui_engine_register(&engine, &counter);
    press();
    CHECK_EQ_U64(test, counted(), counter_start);
    CHECK_EQ_U64(test, sent(records_kind_agent_call), 1);
    CHECK_EQ_U64(test, sent(records_kind_action), 0);
    jui_engine_outbox_clear(&engine);
    settle(records_code_expression_error, false);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sent(records_kind_error), 1);
    CHECK_EQ_U64(test, counted(), counter_start);
}

static void an_answered_argument_feeds_the_call(ctest_t *test) {
    screen(true);
    (void)jui_engine_register(&engine, &counter);
    press();
    settle(0, true);
    press();
    CHECK_EQ_U64(test, counted(), counter_start + looked_up_step);
    CHECK_EQ_U64(test, sent(records_kind_agent_call), 0);
}

static uint32_t emails_after(uint32_t numbers) {
    records_program_reset(&writer);
    for (uint32_t i = 0; i < numbers; i++) {
        records_program_number(&writer, i);
    }
    for (uint32_t i = 0; i < emails; i++) {
        text_op(records_op_string, "value");
        text_op(records_op_string, "test@test.c");
        records_program_emit(&writer, records_op_object, 1, 0);
        text_op(records_op_call, "email");
    }
    records_program_emit(&writer, records_op_list, numbers + emails, 0);
    records_program_emit(&writer, records_op_concat, 1, 0);
    return records_program_finish(&writer, long_program, sizeof long_program);
}

static void numbers_on_screen(uint32_t numbers) {
    JuiBytes value = {long_program, emails_after(numbers)};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 2000, 8000);
    kit_component(&engine, slot_root, "root", "Text");
    kit_program(&engine, slot_root, "text", value);
    jui_engine_frame(&engine);
}

static void a_value_without_room_is_counted(ctest_t *test) {
    numbers_on_screen(most_numbers);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, engine.frame.draw_count, 1);
    numbers_on_screen(most_numbers + 1);
    CHECK(test, engine.frame.refused > 0);
}

CTEST_SUITE("functions",
            { "a_basic_call_runs_the_package_that_declares_it", a_basic_call_runs_the_package_that_declares_it },
            { "a_package_with_components_never_binds_to_basic", a_package_with_components_never_binds_to_basic },
            { "an_undeclared_call_goes_to_the_agent", an_undeclared_call_goes_to_the_agent },
            { "a_listed_function_stays_local_before_its_package", a_listed_function_stays_local_before_its_package },
            { "unended_function_names_are_malformed", unended_function_names_are_malformed },
            { "a_pending_argument_holds_the_call", a_pending_argument_holds_the_call },
            { "an_answered_argument_feeds_the_call", an_answered_argument_feeds_the_call },
            { "a_value_without_room_is_counted", a_value_without_room_is_counted })
