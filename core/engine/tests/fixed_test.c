#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"
#include "records/program.h"

enum {
    slot_root,
    slot_probe,
    fixed_catalog = 1,
    fixed_hash = 0x5eed1500,
    kind_input = 0,
    kind_plain = 1,
    kind_editor = 2,
    kind_number = 3,
    kind_wide = 4,
    value_key = 1,
    probe_width = 200,
    probe_height = 40,
    program_bytes = 128,
    key_a = 'a',
    key_c = 'c',
    key_enter = records_key_named_base + records_named_enter,
    key_tab = records_key_named_base + records_named_tab
};

static JuiEngine engine;
static uint32_t seen[sdk_event_count];
static uint8_t program[program_bytes];
static RecordsProgramWriter writer;

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(probe_width, probe_height) : 0;
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    sdk_drag_area(node, point, size);
    sdk_a11y(node, sdk_role_slider, value_key);
    if (sdk_focused(node) != 0) {
        sdk_key_editor(node, sdk_editor_number);
    }
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_editor(node, value_key, 0);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_textbox, value_key);
}

static uint32_t probe_event(SdkNode node, uint32_t kind, uint32_t argument) {
    seen[kind]++;
    return node != sdk_node_none || argument != 0 ? 1 : 0;
}

static const SdkComponent components[] = {{0, probe_measure, probe_paint, probe_event, sdk_value_slot + value_key},
                                          {0, probe_measure, probe_paint, probe_event, 0},
                                          {0, probe_measure, editor_paint, probe_event, sdk_value_slot + value_key},
                                          {0, probe_measure, probe_paint, probe_event, sdk_value_number + sdk_value_slot + value_key},
                                          {0, probe_measure, probe_paint, probe_event, sdk_value_wide + sdk_value_slot + value_key}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = fixed_hash, .component_count = 5, .components = components};

typedef enum {
    given_nothing,
    given_text,
    given_path,
    given_both
} Given;

static void op_text(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void give(Given given) {
    records_program_reset(&writer);
    if (given == given_text || given == given_both) {
        op_text(records_op_string, "Tea");
    }
    if (given == given_path || given == given_both) {
        op_text(records_op_path, "/value");
    }
    if (given == given_both) {
        records_program_emit(&writer, records_op_list, 2, 0);
    }
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    kit_slot_program(&engine, slot_probe, value_key, (JuiBytes){program, length});
}

static void screen(uint32_t kind, Given given) {
    static const uint32_t root[] = {slot_probe};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, fixed_catalog, "https://example.org/fixed.json", fixed_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_probe, fixed_catalog, kind);
    if (given != given_nothing) {
        give(given);
    }
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
    memset(seen, 0, sizeof seen);
}

static void use(void) {
    kit_click(&engine, 10, 10);
    jui_engine_frame(&engine);
    kit_type(&engine, "5");
    kit_key(&engine, key_enter, 0);
    jui_engine_frame(&engine);
}

static uint32_t told_agent(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    uint32_t offset = 0;
    while (offset < outbox.length && records_check(outbox.bytes + offset, outbox.length - offset) > 0) {
        const RecordsError *error = (const void *)(outbox.bytes + offset);
        found += error->header.kind == records_kind_error && error->component == slot_probe ? 1 : 0;
        offset += error->header.length;
    }
    return found;
}

static bool told_read_only(void) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == kit_node_of(&engine, slot_probe)) {
            return (engine.frame.a11y[i].flags & sdk_a11y_read_only) != 0;
        }
    }
    return false;
}

static void takes_everything(ctest_t *test) {
    use();
    CHECK_EQ_U64(test, seen[sdk_event_press], 1);
    CHECK_EQ_U64(test, seen[sdk_event_release], 1);
    CHECK_EQ_U64(test, seen[sdk_event_text], 1);
    CHECK_EQ_U64(test, seen[sdk_event_key], 1);
    CHECK_EQ_U64(test, engine.frame.drag_areas.count, 1);
    CHECK(test, jui_frame_wants_keyboard(&engine));
    CHECK(test, !told_read_only());
}

static void takes_nothing(ctest_t *test) {
    use();
    CHECK_EQ_U64(test, seen[sdk_event_press], 0);
    CHECK_EQ_U64(test, seen[sdk_event_release], 0);
    CHECK_EQ_U64(test, seen[sdk_event_text], 0);
    CHECK_EQ_U64(test, seen[sdk_event_key], 0);
    CHECK_EQ_U64(test, engine.frame.drag_areas.count, 0);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_probe)]);
    CHECK(test, !jui_frame_wants_keyboard(&engine));
    CHECK(test, told_read_only());
}

static void a_value_with_a_path_takes_input(ctest_t *test) {
    screen(kind_input, given_path);
    takes_everything(test);
}

static void a_fixed_value_keeps_input_out(ctest_t *test) {
    screen(kind_input, given_text);
    takes_nothing(test);
}

static void a_computed_value_keeps_input_out(ctest_t *test) {
    screen(kind_input, given_both);
    takes_nothing(test);
}

static void a_value_left_out_keeps_input_out(ctest_t *test) {
    screen(kind_input, given_nothing);
    takes_nothing(test);
}

static void a_component_that_writes_nothing_is_never_read_only(ctest_t *test) {
    screen(kind_plain, given_nothing);
    takes_everything(test);
    screen(kind_plain, given_text);
    takes_everything(test);
}

static void a_fixed_text_field_takes_the_press_and_no_letter(ctest_t *test) {
    screen(kind_editor, given_text);
    use();
    CHECK_EQ_U64(test, seen[sdk_event_press], 1);
    CHECK_EQ_U64(test, seen[sdk_event_release], 0);
    CHECK_EQ_U64(test, seen[sdk_event_text], 0);
    CHECK(test, !jui_frame_wants_keyboard(&engine));
    CHECK(test, told_read_only());
}

static void a_fixed_text_field_is_copied_by_keyboard(ctest_t *test) {
    screen(kind_editor, given_text);
    use();
    kit_key(&engine, key_a, records_modifier_control);
    kit_key(&engine, key_c, records_modifier_control);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_copy);
    CHECK(test, kit_text_is((JuiBytes){engine.clip, engine.clip_length}, "Tea"));
}

static void a_value_that_gets_a_path_takes_input_again(ctest_t *test) {
    screen(kind_input, given_text);
    takes_nothing(test);
    give(given_path);
    jui_engine_frame(&engine);
    memset(seen, 0, sizeof seen);
    takes_everything(test);
}

static void the_agent_is_told_once_and_only_when_a_person_tries(ctest_t *test) {
    screen(kind_input, given_text);
    CHECK_EQ_U64(test, told_agent(), 0);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, told_agent(), 0);
    kit_key(&engine, key_enter, 0);
    CHECK_EQ_U64(test, told_agent(), 1);
    use();
    CHECK_EQ_U64(test, told_agent(), 1);
}

static void a_press_and_a_letter_each_tell_the_agent(ctest_t *test) {
    screen(kind_input, given_text);
    kit_click(&engine, 10, 10);
    CHECK_EQ_U64(test, told_agent(), 1);
    screen(kind_editor, given_text);
    kit_click(&engine, 10, 10);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, told_agent(), 0);
    kit_right_press(&engine, 10, 10);
    CHECK_EQ_U64(test, told_agent(), 0);
    kit_type(&engine, "5");
    CHECK_EQ_U64(test, told_agent(), 1);
}

static void the_agent_is_told_nothing_where_input_arrives(ctest_t *test) {
    screen(kind_input, given_path);
    use();
    CHECK_EQ_U64(test, told_agent(), 0);
    screen(kind_plain, given_text);
    use();
    CHECK_EQ_U64(test, told_agent(), 0);
}

static bool closed_by(uint32_t kind, double number) {
    screen(kind, given_path);
    kit_data_number(&engine, "/value", number);
    jui_engine_frame(&engine);
    return told_read_only() && told_agent() == 1;
}

static void a_number_the_input_cannot_hold_closes_it(ctest_t *test) {
    CHECK(test, !closed_by(kind_number, 2147483647.0));
    CHECK(test, !closed_by(kind_number, -2147483647.0));
    CHECK_EQ_U64(test, told_agent(), 0);
    CHECK(test, closed_by(kind_number, 2147483648.0));
    CHECK(test, closed_by(kind_number, -2147483648.0));
    CHECK(test, !closed_by(kind_wide, 9007199254740991.0));
    CHECK(test, !closed_by(kind_wide, -9007199254740991.0));
    CHECK(test, closed_by(kind_wide, 9007199254740992.0));
    CHECK(test, !closed_by(kind_input, 9007199254740992.0));
}

static void a_text_closes_a_number_input_until_a_number_comes(ctest_t *test) {
    screen(kind_number, given_path);
    takes_everything(test);
    kit_data_text(&engine, "/value", "two");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, told_agent(), 1);
    memset(seen, 0, sizeof seen);
    takes_nothing(test);
    CHECK_EQ_U64(test, told_agent(), 1);
    kit_data_number(&engine, "/value", 2);
    jui_engine_frame(&engine);
    memset(seen, 0, sizeof seen);
    takes_everything(test);
}

CTEST_SUITE("fixed",
            { "the_agent_is_told_once_and_only_when_a_person_tries", the_agent_is_told_once_and_only_when_a_person_tries },
            { "a_press_and_a_letter_each_tell_the_agent", a_press_and_a_letter_each_tell_the_agent },
            { "the_agent_is_told_nothing_where_input_arrives", the_agent_is_told_nothing_where_input_arrives },
            { "a_value_with_a_path_takes_input", a_value_with_a_path_takes_input },
            { "a_fixed_value_keeps_input_out", a_fixed_value_keeps_input_out },
            { "a_computed_value_keeps_input_out", a_computed_value_keeps_input_out },
            { "a_value_left_out_keeps_input_out", a_value_left_out_keeps_input_out },
            { "a_component_that_writes_nothing_is_never_read_only", a_component_that_writes_nothing_is_never_read_only },
            { "a_fixed_text_field_takes_the_press_and_no_letter", a_fixed_text_field_takes_the_press_and_no_letter },
            { "a_fixed_text_field_is_copied_by_keyboard", a_fixed_text_field_is_copied_by_keyboard },
            { "a_value_that_gets_a_path_takes_input_again", a_value_that_gets_a_path_takes_input_again },
            { "a_number_the_input_cannot_hold_closes_it", a_number_the_input_cannot_hold_closes_it },
            { "a_text_closes_a_number_input_until_a_number_comes", a_text_closes_a_number_input_until_a_number_comes })
