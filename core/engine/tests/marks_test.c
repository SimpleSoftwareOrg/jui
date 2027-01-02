#include "core/frame/names.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_group,
    slot_field,
    slot_open,
    slot_send,
    slot_other_root,
    slot_dummy_first = 10,
    marks_catalog = 1,
    marks_hash = 0x5eed0001,
    field_size = 40,
    group_label = 0,
    group_error = 1,
    field_off = 0,
    field_value = 1,
    send_action = 0,
    program_bytes = 96
};

static JuiEngine engine;
static uint32_t pressed;

static uint32_t error_shown;
static uint32_t edit_step;

static SdkSize fixed_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(field_size * 4, field_size) : 0;
}

static bool group_shows_error(SdkNode node, SdkNode child) {
    return sdk_text_length(node, group_error) > 0 && sdk_changed(node) == 0 && sdk_changed(child) == 0;
}

static void group_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode child = sdk_child(node, 0);
    bool err = group_shows_error(node, child);
    error_shown = err ? 1 : 0;
    sdk_a11y_name_from(child, node, group_label);
    sdk_a11y_hint(child, sdk_a11y_required | (err ? sdk_a11y_invalid : 0), node, err ? group_error : group_label);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
    sdk_place(child, point, size);
}

static void field_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_number(node, field_off) != 0) {
        sdk_disable(node);
    }
    sdk_rect(point, size, sdk_box_field);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_textbox, sdk_slot_count);
}

static uint32_t field_event(SdkNode node, uint32_t kind, uint32_t argument) {
    pressed += node != sdk_node_none && kind == sdk_event_press ? 1 + 0 * argument : 0;
    if (kind == sdk_event_text) {
        sdk_scratch_clear();
        (void)sdk_scratch_put('0' + (edit_step++ % 9));
        sdk_write_text(node, field_value, sdk_ref_scratch);
    }
    return 1;
}

static void send_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_button);
    sdk_focus(node, point, size);
}

static uint32_t send_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_release && argument != 0) {
        return sdk_action(node, send_action);
    }
    return kind == sdk_event_press ? 1 : 0;
}

static SdkSize dummy_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? 0 : 0;
}

static void dummy_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    sdk_a11y_hint(node, 0, node, group_label);
}

static const SdkComponent components[] = {{0, fixed_measure, group_paint, 0, 0},
                                          {0, fixed_measure, field_paint, field_event, 0},
                                          {0, fixed_measure, send_paint, send_event, 0},
                                          {0, dummy_measure, dummy_paint, 0, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = marks_hash, .component_count = 4, .components = components};

static void screen(double off) {
    static const uint32_t root[] = {slot_group, slot_open};
    static const uint32_t group[] = {slot_field};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, marks_catalog, "https://example.org/marks.json", marks_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 2);
    kit_typed(&engine, slot_group, marks_catalog, 0);
    kit_children(&engine, slot_group, group, 1);
    kit_slot_bound(&engine, slot_group, group_label, "/label");
    kit_typed(&engine, slot_field, marks_catalog, 1);
    kit_slot_bound(&engine, slot_field, field_off, "/off");
    kit_typed(&engine, slot_open, marks_catalog, 1);
    kit_data_text(&engine, "/label", "Deposit");
    kit_data_number(&engine, "/off", off);
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
    pressed = 0;
}

static const JuiA11y *entry_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return &engine.frame.a11y[i];
        }
    }
    return 0;
}

static bool targeted(uint32_t slot) {
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        if (engine.frame.targets[i].node == kit_node_of(&engine, slot)) {
            return true;
        }
    }
    return false;
}

static uint32_t box_of(uint32_t slot) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_rect && engine.frame.draws[i].node == kit_node_of(&engine, slot)) {
            return engine.frame.draws[i].style;
        }
    }
    return 0;
}

static void a_disabled_node_takes_no_focus_or_press(ctest_t *test) {
    screen(1);
    CHECK(test, !targeted(slot_field));
    CHECK(test, targeted(slot_open));
    CHECK(test, (entry_of(slot_field)->flags & sdk_a11y_disabled) != 0);
    CHECK(test, (entry_of(slot_open)->flags & sdk_a11y_disabled) == 0);
    CHECK(test, (box_of(slot_field) >> sdk_variant_shift & sdk_variant_disabled) != 0);
    CHECK(test, (box_of(slot_open) >> sdk_variant_shift & sdk_variant_disabled) == 0);
    kit_click(&engine, 10, 10);
    CHECK_EQ_U64(test, pressed, 0);
}

static void an_enabled_node_takes_presses(ctest_t *test) {
    screen(0);
    CHECK(test, targeted(slot_field));
    kit_click(&engine, 10, 10);
    CHECK_EQ_U64(test, pressed, 1);
}

static void a_container_names_its_field(ctest_t *test) {
    screen(0);
    const JuiA11y *field = entry_of(slot_field);
    JuiBytes name = jui_frame_name(&engine, field->node, field->text_offset, field->text_length);
    CHECK(test, kit_text_is(name, "Deposit"));
    CHECK_EQ_U64(test, entry_of(slot_open)->text_length, 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void a_container_flags_and_describes_its_field(ctest_t *test) {
    screen(0);
    const JuiA11y *field = entry_of(slot_field);
    CHECK(test, (field->flags & sdk_a11y_required) != 0);
    CHECK(test, (entry_of(slot_open)->flags & sdk_a11y_required) == 0);
    uint32_t described = 0;
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        JuiBytes text = {engine.frame.text + engine.frame.descriptions[i].offset, engine.frame.descriptions[i].length};
        described += engine.frame.descriptions[i].node == field->node && kit_text_is(text, "Deposit") ? 1 : 0;
    }
    CHECK_EQ_U64(test, described, 1);
}

static void add_send_action(void) {
    static RecordsProgramWriter writer;
    uint8_t bytes[program_bytes];
    records_program_reset(&writer);
    records_program_text(&writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&writer, records_op_string, (const uint8_t *)"send", 4);
    records_program_emit(&writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&writer, bytes, sizeof bytes);
    kit_slot_program(&engine, slot_send, send_action, (JuiBytes){bytes, length});
}

static void add_late_nodes(void) {
    static const uint32_t group[] = {slot_field};
    kit_typed(&engine, slot_group, marks_catalog, 0);
    kit_children(&engine, slot_group, group, 1);
    kit_slot_bound(&engine, slot_group, group_label, "/label");
    kit_slot_bound(&engine, slot_group, group_error, "/errors/name");
    kit_typed(&engine, slot_field, marks_catalog, 1);
    kit_slot_bound(&engine, slot_field, field_off, "/off");
    kit_slot_bound(&engine, slot_field, field_value, "/form/name");
    kit_typed(&engine, slot_send, marks_catalog, 2);
    add_send_action();
}

static void late_screen(uint32_t dummies) {
    static uint32_t root[jui_name_cap + 2];
    uint32_t count = 0;
    error_shown = 0;
    edit_step = 1;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, marks_catalog, "https://example.org/marks.json", marks_hash);
    kit_component(&engine, slot_root, "root", "Column");
    for (uint32_t i = 0; i < dummies; i++) {
        kit_typed(&engine, slot_dummy_first + i, marks_catalog, 3);
        kit_slot_bound(&engine, slot_dummy_first + i, group_label, "/label");
        root[count++] = slot_dummy_first + i;
    }
    add_late_nodes();
    root[count++] = slot_send;
    root[count++] = slot_group;
    kit_children(&engine, slot_root, root, count);
    kit_data_text(&engine, "/label", "Name");
    kit_data_text(&engine, "/form/name", "Ana");
    kit_data_text(&engine, "/errors/name", "");
    kit_data_number(&engine, "/off", 0);
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
}

static void click_node(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    kit_click(&engine, sdk_left(engine.frame.point[node]) + 10, sdk_top(engine.frame.point[node]) + 10);
    jui_engine_frame(&engine);
}

static void edit_field(void) {
    click_node(slot_field);
    kit_type(&engine, "a");
    jui_engine_frame(&engine);
}

static void late_error_is_judged_anew_when_field_is_hidden(ctest_t *test) {
    static const uint32_t shown[] = {slot_send, slot_group};
    static const uint32_t hidden[] = {slot_send};
    late_screen(0);
    click_node(slot_send);
    CHECK_EQ_U64(test, engine.action_count, 1);
    edit_field();
    kit_data_text(&engine, "/errors/name", "Late");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 0);
    kit_children(&engine, slot_root, hidden, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_node_of(&engine, slot_field), jui_row_none);
    click_node(slot_send);
    kit_children(&engine, slot_root, shown, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 0);
    kit_data_text(&engine, "/errors/name", "Fresh");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 1);
    edit_field();
    kit_children(&engine, slot_root, hidden, 1);
    jui_engine_frame(&engine);
    click_node(slot_send);
    kit_data_text(&engine, "/errors/name", "While hidden");
    kit_children(&engine, slot_root, shown, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 1);
}

static void late_error_is_judged_anew_past_name_cap(ctest_t *test) {
    late_screen(jui_name_cap);
    CHECK_EQ_U64(test, engine.frame.marks.name_count, jui_name_cap);
    CHECK_EQ_U64(test, jui_frame_hinted_by(&engine.frame, kit_node_of(&engine, slot_field)), kit_node_of(&engine, slot_group));
    click_node(slot_send);
    CHECK_EQ_U64(test, engine.action_count, 1);
    edit_field();
    kit_data_text(&engine, "/errors/name", "Late");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 0);
    click_node(slot_send);
    CHECK_EQ_U64(test, engine.action_count, 2);
    kit_data_text(&engine, "/errors/name", "Fresh");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 1);
}

static void late_error_survives_root_replacement(ctest_t *test) {
    static const uint32_t shown[] = {slot_send, slot_group};
    late_screen(0);
    uint32_t first_root = engine.frame.row[0];
    click_node(slot_send);
    CHECK_EQ_U64(test, engine.action_count, 1);
    kit_component(&engine, slot_other_root, "root", "Column");
    kit_children(&engine, slot_other_root, shown, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_node_of(&engine, slot_other_root), 0);
    CHECK(test, engine.frame.row[0] != first_root);
    edit_field();
    kit_data_text(&engine, "/errors/name", "Late");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 0);
    click_node(slot_send);
    CHECK_EQ_U64(test, engine.action_count, 2);
    kit_data_text(&engine, "/errors/name", "Fresh");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 1);
}

static void create_surface(uint32_t surface, const char *name) {
    _Alignas(8) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, 100 + surface);
    RecordsSurfaceCreate *record = records_writer_start(&writer, records_kind_surface_create, 0);
    record->surface = surface;
    record->catalog = 0;
    record->surface_id = records_writer_tail(&writer, name, 6);
    uint32_t length = records_writer_finish(&writer);
    kit_raw(&engine, buffer, length);
}

static void sent_flag_is_per_surface(ctest_t *test) {
    static const uint32_t shown[] = {slot_send, slot_group};
    late_screen(0);
    click_node(slot_send);
    CHECK(test, engine.notices[0].sent);
    create_surface(1, "second");
    CHECK(test, !engine.notices[1].sent);
    engine.notices[1].sent = true;
    kit_delete(&engine);
    CHECK(test, !engine.notices[0].sent);
    CHECK(test, engine.notices[1].sent);
    create_surface(0, "reborn");
    CHECK(test, !engine.notices[0].sent);
    kit_component(&engine, slot_other_root, "root", "Column");
    add_late_nodes();
    kit_children(&engine, slot_other_root, shown, 2);
    kit_data_text(&engine, "/label", "Name");
    kit_data_text(&engine, "/form/name", "Ana");
    kit_data_text(&engine, "/errors/name", "");
    kit_data_number(&engine, "/off", 0);
    jui_engine_frame(&engine);
    edit_field();
    kit_data_text(&engine, "/errors/name", "Before send");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, error_shown, 1);
}

CTEST_SUITE("marks",
           { "a_disabled_node_takes_no_focus_or_press", a_disabled_node_takes_no_focus_or_press },
           { "an_enabled_node_takes_presses", an_enabled_node_takes_presses },
           { "a_container_names_its_field", a_container_names_its_field },
           { "a_container_flags_and_describes_its_field", a_container_flags_and_describes_its_field },
           { "late_error_is_judged_anew_when_field_is_hidden", late_error_is_judged_anew_when_field_is_hidden },
           { "late_error_is_judged_anew_past_name_cap", late_error_is_judged_anew_past_name_cap },
           { "late_error_survives_root_replacement", late_error_survives_root_replacement },
           { "sent_flag_is_per_surface", sent_flag_is_per_surface })
