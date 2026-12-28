#include <string.h>

#include "core/frame/names.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/nav/src/catalog.h"
#include "records/records.h"

enum {
    icon_home = 21,
    icon_person = 26,
    view_width = 360,
    view_height = 320,
    outside_left = 340,
    outside_top = 200,
    buffer_bytes = 256
};

static uint8_t record_buffer[buffer_bytes];
static uint8_t program_bytes[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program;
static uint32_t sequence;

static void apply_writer(void) {
    JuiBytes bytes = {record_buffer, records_writer_finish(&writer)};
    kit_refused += jui_engine_apply(&kit_engine, bytes) != jui_apply_ok ? 1 : 0;
}

static void *begin_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, record_buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void put_bool(const char *path, bool value) {
    RecordsDataWrite *record = begin_record(records_kind_data_write);
    record->value = records_value_boolean;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    record->number = value ? 1 : 0;
    apply_writer();
}

static void put_pointer(uint32_t phase, int32_t left, int32_t top) {
    RecordsPointer *record = begin_record(records_kind_pointer);
    record->phase = phase;
    record->pos_x = left * jui_pointer_unit;
    record->pos_y = top * jui_pointer_unit;
    apply_writer();
}

static void tap_at(int32_t left, int32_t top) {
    put_pointer(records_pointer_down, left, top);
    jui_engine_frame(&kit_engine);
    put_pointer(records_pointer_up, left, top);
    jui_engine_frame(&kit_engine);
}

static void set_label(uint32_t component, const char *label) {
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"label", 5);
    records_program_text(&program, records_op_string, (const uint8_t *)label, (uint32_t)strlen(label));
    records_program_emit(&program, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program, program_bytes, buffer_bytes);
    RecordsProperty *record = begin_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_program;
    record->key_name = records_writer_tail(&writer, "@accessibility", 14);
    record->text = records_writer_tail(&writer, program_bytes, length);
    apply_writer();
}

static uint32_t a11y_count_for(uint32_t node) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        if (kit_engine.frame.a11y[i].node == node) {
            count++;
        }
    }
    return count;
}

static bool has_role(uint32_t slot, uint32_t role) {
    uint32_t node = kit_node_for(slot);
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        if (kit_engine.frame.a11y[i].node == node && kit_engine.frame.a11y[i].role == role) {
            return true;
        }
    }
    return false;
}

static bool has_neither_role(uint32_t slot) {
    return !has_role(slot, sdk_role_dialog) && !has_role(slot, sdk_role_navigation);
}

static bool role_is(uint32_t slot, uint32_t role, const char *label) {
    uint32_t node = kit_node_for(slot);
    return a11y_count_for(node) == 1 && kit_a11y_is(node, role, label);
}

static bool items_in_order(void) {
    uint32_t first = kit_node_for(3);
    uint32_t second = kit_node_for(4);
    return first != 0 && second != 0 && kit_a11y_is(first, sdk_role_link, "Home") &&
           kit_a11y_is(second, sdk_role_link, "Staff") && first < second;
}

static void build_drawer_scene(uint32_t variant, bool open, bool labelled) {
    uint32_t root_kids[] = {1, 2};
    uint32_t drawer_kids[] = {3, 4};
    uint32_t menu_child[] = {5};
    sequence = 100;
    kit_setup_tree(view_width, view_height);
    kit_add_basic(0, "Column");
    kit_set_children(0, root_kids, 2);
    kit_add_basic(1, "Button");
    kit_set_child(1, menu_child);
    kit_add_text(5, "Menu");
    kit_add_nav(2, nav_drawer);
    kit_set_text(2, nav_drawer_route, "home");
    kit_set_num(2, nav_drawer_variant, variant);
    kit_set_bound(2, nav_drawer_open, "/drawer");
    if (labelled) {
        set_label(2, "Sections");
    }
    kit_set_children(2, drawer_kids, 2);
    kit_add_item(3, "Home", "home", icon_home);
    kit_add_item(4, "Staff", "staff", icon_person);
    put_bool("/drawer", open);
}

static void modal_open_is_dialog_docked_is_navigation_closed_is_neither(ctest_t *test) {
    build_drawer_scene(nav_drawer_variant_permanent, false, true);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, role_is(2, sdk_role_navigation, "Sections"));
    CHECK(test, items_in_order());

    put_bool("/drawer", false);
    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_modal);
    jui_engine_frame(&kit_engine);
    CHECK(test, has_neither_role(2));

    put_bool("/drawer", true);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_dialog, "Sections"));
    CHECK(test, items_in_order());

    build_drawer_scene(nav_drawer_variant_modal, false, false);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, a11y_count_for(kit_node_for(2)), 0);
    CHECK(test, has_neither_role(2));
}

static void changing_variant_while_open_flips_role_in_the_same_frame(ctest_t *test) {
    build_drawer_scene(nav_drawer_variant_permanent, true, true);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, role_is(2, sdk_role_navigation, "Sections"));

    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_modal);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_dialog, "Sections"));
    CHECK(test, items_in_order());

    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_permanent);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_navigation, "Sections"));
    CHECK(test, items_in_order());

    put_bool("/drawer", false);
    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_modal);
    jui_engine_frame(&kit_engine);
    CHECK(test, has_neither_role(2));
}

static void a_rail_keeps_the_navigation_role(ctest_t *test) {
    uint32_t root[] = {1};
    uint32_t kids[] = {2};
    kit_setup_tree(view_width, view_height);
    kit_add_basic(0, "Row");
    kit_set_children(0, root, 1);
    kit_add_nav(1, nav_navigation_rail);
    kit_set_children(1, kids, 1);
    kit_add_item(2, "Home", "home", icon_home);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(1, sdk_role_navigation, ""));
}

static void open_and_focus_staff(ctest_t *test, uint32_t home_row, uint32_t staff_row) {
    put_bool("/drawer", true);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_dialog, "Sections"));
    CHECK_EQ_U64(test, kit_engine.focus.row, home_row);
    kit_press_key(records_key_named_base + records_named_tab);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_engine.focus.row, staff_row);
}

static void unlabelled_modal_drawer_is_named_navigation_and_label_wins(ctest_t *test) {
    const char *long_note = "A long footer note that wraps past two lines inside the narrow drawer panel and must be truncated before drawing.";
    build_drawer_scene(nav_drawer_variant_permanent, true, false);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, role_is(2, sdk_role_navigation, ""));

    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_modal);
    kit_set_text(2, nav_drawer_note, long_note);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_refused, 0);
    CHECK(test, role_is(2, sdk_role_dialog, "Navigation"));
    CHECK(test, items_in_order());

    set_label(2, "Actions");
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_dialog, "Actions"));
    CHECK(test, items_in_order());

    kit_set_num(2, nav_drawer_variant, nav_drawer_variant_permanent);
    jui_engine_frame(&kit_engine);
    CHECK(test, role_is(2, sdk_role_navigation, "Actions"));
}

static void escape_and_outside_press_close_modal_drawer_and_restore_focus(ctest_t *test) {
    build_drawer_scene(nav_drawer_variant_modal, false, true);
    jui_engine_frame(&kit_engine);
    uint32_t menu_row = jui_component_row(&kit_engine.tables, 1);
    uint32_t home_row = jui_component_row(&kit_engine.tables, 3);
    uint32_t staff_row = jui_component_row(&kit_engine.tables, 4);

    kit_press_key(records_key_named_base + records_named_tab);
    jui_engine_frame(&kit_engine);
    CHECK_EQ_U64(test, kit_engine.focus.row, menu_row);

    open_and_focus_staff(test, home_row, staff_row);
    kit_press_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&kit_engine);
    CHECK(test, has_neither_role(2));
    CHECK_EQ_U64(test, kit_engine.focus.row, menu_row);

    open_and_focus_staff(test, home_row, staff_row);
    tap_at(outside_left, outside_top);
    CHECK(test, has_neither_role(2));
    CHECK_EQ_U64(test, kit_engine.focus.row, menu_row);
}

CTEST_SUITE("drawer",
            { "modal_open_is_dialog_docked_is_navigation_closed_is_neither", modal_open_is_dialog_docked_is_navigation_closed_is_neither },
            { "changing_variant_while_open_flips_role_in_the_same_frame", changing_variant_while_open_flips_role_in_the_same_frame },
            { "a_rail_keeps_the_navigation_role", a_rail_keeps_the_navigation_role },
            { "unlabelled_modal_drawer_is_named_navigation_and_label_wins", unlabelled_modal_drawer_is_named_navigation_and_label_wins },
            { "escape_and_outside_press_close_modal_drawer_and_restore_focus", escape_and_outside_press_close_modal_drawer_and_restore_focus })
