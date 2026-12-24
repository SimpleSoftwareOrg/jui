#include "core/frame/names.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_group,
    slot_field,
    slot_open,
    marks_catalog = 1,
    marks_hash = 0x5eed0001,
    field_size = 40,
    group_label = 0,
    field_off = 0
};

static JuiEngine engine;
static uint32_t pressed;

static SdkSize fixed_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(field_size * 4, field_size) : 0;
}

static void group_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode child = sdk_child(node, 0);
    sdk_a11y_name_from(child, node, group_label);
    sdk_a11y_hint(child, sdk_a11y_required, node, group_label);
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
    return 1;
}

static const SdkComponent components[] = {{0, fixed_measure, group_paint, 0, 0}, {0, fixed_measure, field_paint, field_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = marks_hash, .component_count = 2, .components = components};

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
    jui_engine_register(&engine, &package);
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

CTEST_SUITE("marks",
           { "a_disabled_node_takes_no_focus_or_press", a_disabled_node_takes_no_focus_or_press },
           { "an_enabled_node_takes_presses", an_enabled_node_takes_presses },
           { "a_container_names_its_field", a_container_names_its_field },
           { "a_container_flags_and_describes_its_field", a_container_flags_and_describes_its_field })
