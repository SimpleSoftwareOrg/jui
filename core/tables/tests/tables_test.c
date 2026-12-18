#include <string.h>

#include "ctest/ctest.h"
#include "core/expr/expr.h"
#include "core/tables/tables.h"

static JuiTables tables;
static RecordsProgramWriter writer;
static uint8_t program[4096];
static uint8_t children[256];

static JuiBytes text(const char *value) {
    JuiBytes bytes = {(const uint8_t *)value, (uint32_t)strlen(value)};
    return bytes;
}

static JuiBytes path_program(const char *path) {
    records_program_reset(&writer);
    records_program_text(&writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    return bytes;
}

static JuiBytes string_program(const char *value) {
    records_program_reset(&writer);
    records_program_text(&writer, records_op_string, (const uint8_t *)value, (uint32_t)strlen(value));
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    return bytes;
}

static uint32_t define(uint32_t surface, uint32_t slot, uint32_t kind) {
    JuiDefinition definition = {surface, slot, jui_catalog_basic, kind, slot == 0};
    uint32_t row = jui_row_none;
    return jui_component_define(&tables, &definition, &row) == jui_tables_ok ? row : jui_row_none;
}

static void fresh(void) {
    jui_tables_init(&tables);
    jui_surface_create(&tables, 0, jui_catalog_basic);
    jui_tables_clean(&tables);
}

static void surface_rules(ctest_t *test) {
    jui_tables_init(&tables);
    CHECK_EQ_U64(test, jui_surface_create(&tables, 3, jui_catalog_basic), jui_tables_ok);
    CHECK_EQ_U64(test, jui_surface_create(&tables, 3, jui_catalog_basic), jui_tables_exists);
    CHECK_EQ_U64(test, jui_surface_create(&tables, 4, jui_catalog_count), jui_tables_unknown_catalog);
    CHECK_EQ_U64(test, jui_surface_create(&tables, jui_surface_cap, 0), jui_tables_invalid);
    CHECK(test, define(5, 1, 0) == jui_row_none);
    uint32_t row = define(3, 0, 2);
    CHECK_EQ_U64(test, jui_surface_root(&tables, 3), row);
    jui_surface_delete(&tables, 3);
    CHECK(test, !jui_surface_live(&tables, 3));
    CHECK_EQ_U64(test, jui_component_row(&tables, 0), jui_row_none);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), 0);
}

static void fields_set_and_redefine(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 9, 1);
    CHECK_EQ_U64(test, jui_component_slot_id(&tables, row), 9);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 2, string_program("hello")), jui_tables_ok);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 5, string_program("other")), jui_tables_ok);
    CHECK(test, jui_component_field(&tables, row, 2).length > 0);
    CHECK_EQ_U64(test, jui_component_field(&tables, row, 3).length, 0);
    jui_component_set_state(&tables, row, 77);
    CHECK_EQ_U64(test, define(0, 9, 4), row);
    CHECK_EQ_U64(test, jui_component_kind(&tables, row), 4);
    CHECK_EQ_U64(test, jui_component_field(&tables, row, 2).length, 0);
    CHECK_EQ_U64(test, jui_component_state(&tables, row), 77);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, jui_field_count, string_program("x")), jui_tables_invalid);
}

static void cap_and_cap_plus_one(ctest_t *test) {
    fresh();
    for (uint32_t slot = 0; slot < jui_row_cap; slot++) {
        CHECK(test, define(0, slot, 0) != jui_row_none);
    }
    CHECK_EQ_U64(test, define(0, jui_row_cap, 0), jui_row_none);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), jui_row_cap);
}

static JuiBytes child_list(const uint32_t *slots, uint32_t count) {
    children[0] = jui_children_tag_list;
    memcpy(children + 1, slots, count * 4);
    JuiBytes bytes = {children, 1 + count * 4};
    return bytes;
}

static JuiBytes child_template(uint32_t slot, const char *path) {
    children[0] = jui_children_tag_template;
    memcpy(children + 1, &slot, 4);
    memcpy(children + 5, path, strlen(path));
    JuiBytes bytes = {children, 5 + (uint32_t)strlen(path)};
    return bytes;
}

static void children_list_and_template(ctest_t *test) {
    static const uint32_t slots[] = {4, 7, 2};
    uint32_t slot = 0;
    JuiBytes path = {0, 0};
    JuiBytes list = child_list(slots, 3);
    CHECK_EQ_U64(test, jui_children_count(list), 3);
    CHECK(test, jui_children_at(list, 1, &slot) && slot == 7);
    CHECK(test, !jui_children_at(list, 3, &slot));
    CHECK(test, !jui_children_template(list, &slot, &path));
    JuiBytes templated = child_template(11, "/items");
    CHECK(test, jui_children_template(templated, &slot, &path) && slot == 11 && path.length == 6);
    CHECK_EQ_U64(test, jui_children_count(templated), 0);
}

static void marks_follow_bindings(ctest_t *test) {
    fresh();
    uint32_t total = define(0, 1, 0);
    uint32_t name = define(0, 2, 0);
    uint32_t label = define(0, 3, 0);
    uint32_t list = define(0, 4, 3);
    jui_component_set(&tables, total, 0, path_program("/cart/total"));
    jui_component_set(&tables, name, 0, path_program("/user/name"));
    jui_component_set(&tables, label, 0, string_program("Total"));
    jui_component_set(&tables, list, jui_field_children, child_template(1, "/items"));
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/cart/total")), 2);
    CHECK(test, jui_component_dirty(&tables, total));
    CHECK(test, !jui_component_dirty(&tables, name));
    CHECK(test, !jui_component_dirty(&tables, label));
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/")), 3);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 1, text("/")), 0);
}

static void moving_a_slot_between_surfaces(ctest_t *test) {
    fresh();
    jui_surface_create(&tables, 1, jui_catalog_basic);
    uint32_t row = define(0, 6, 0);
    jui_component_set_state(&tables, row, 5);
    uint32_t moved = define(1, 6, 0);
    CHECK(test, moved != jui_row_none);
    CHECK_EQ_U64(test, jui_component_surface(&tables, moved), 1);
    CHECK_EQ_U64(test, jui_component_state(&tables, moved), 0);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), 1);
}

CTEST_SUITE("tables",
            { "surface_rules", surface_rules },
            { "fields_set_and_redefine", fields_set_and_redefine },
            { "cap_and_cap_plus_one", cap_and_cap_plus_one },
            { "children_list_and_template", children_list_and_template },
            { "marks_follow_bindings", marks_follow_bindings },
            { "moving_a_slot_between_surfaces", moving_a_slot_between_surfaces })
