#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "core/expr/expr.h"
#include "core/tables/tables.h"

static JuiTables tables;
static uint8_t scratch[256];

static JuiBytes text(const char *value) {
    JuiBytes bytes = {(const uint8_t *)value, (uint32_t)strlen(value)};
    return bytes;
}

static JuiBytes path_code(const char *path, uint8_t *out) {
    uint32_t length = (uint32_t)strlen(path);
    out[0] = jui_op_path;
    memcpy(out + 1, &length, 4);
    memcpy(out + 5, path, length);
    JuiBytes code = {out, length + 5};
    return code;
}

static uint32_t surface_zero(void) {
    uint32_t surface = 99;
    jui_tables_init(&tables);
    jui_surface_create(&tables, text("main"), text(""), &surface);
    return surface;
}

static JuiComponent component(uint32_t surface, const char *identifier) {
    JuiComponent value;
    memset(&value, 0, sizeof value);
    value.surface = surface;
    value.identifier = text(identifier);
    value.catalog = jui_catalog_basic;
    return value;
}

static void insert_find_update_remove(ctest_t *test) {
    uint32_t surface = surface_zero();
    JuiComponent title = component(surface, "title");
    title.kind = 3;
    title.slots[0] = text("literal");
    CHECK_EQ_U64(test, jui_component_put(&tables, &title), jui_tables_ok);
    uint32_t row = jui_component_find(&tables, surface, text("title"));
    CHECK(test, row != jui_row_none);
    CHECK_EQ_U64(test, jui_component_kind(&tables, row), 3);
    CHECK_EQ_U64(test, jui_component_slot(&tables, row, 0).length, 7);
    title.kind = 4;
    CHECK_EQ_U64(test, jui_component_put(&tables, &title), jui_tables_ok);
    CHECK_EQ_U64(test, jui_component_find(&tables, surface, text("title")), row);
    CHECK_EQ_U64(test, jui_component_kind(&tables, row), 4);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), 1);
    CHECK_EQ_U64(test, jui_component_remove(&tables, surface, text("title")), jui_tables_ok);
    CHECK_EQ_U64(test, jui_component_find(&tables, surface, text("title")), jui_row_none);
    CHECK_EQ_U64(test, jui_component_remove(&tables, surface, text("title")), jui_tables_missing);
}

static void cap_and_cap_plus_one(ctest_t *test) {
    uint32_t surface = surface_zero();
    char identifier[16];
    for (uint32_t i = 0; i < jui_row_cap; i++) {
        snprintf(identifier, sizeof identifier, "c%u", i);
        JuiComponent row = component(surface, identifier);
        CHECK_EQ_U64(test, jui_component_put(&tables, &row), jui_tables_ok);
    }
    JuiComponent extra = component(surface, "extra");
    CHECK_EQ_U64(test, jui_component_put(&tables, &extra), jui_tables_full);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), jui_row_cap);
    for (uint32_t i = 0; i < jui_row_cap; i += 7) {
        snprintf(identifier, sizeof identifier, "c%u", i);
        CHECK(test, jui_component_find(&tables, surface, text(identifier)) != jui_row_none);
    }
    CHECK_EQ_U64(test, jui_component_remove(&tables, surface, text("c500")), jui_tables_ok);
    CHECK_EQ_U64(test, jui_component_put(&tables, &extra), jui_tables_ok);
    CHECK_EQ_U64(test, jui_component_find(&tables, surface, text("c500")), jui_row_none);
}

static void removal_keeps_probe_chains(ctest_t *test) {
    uint32_t surface = surface_zero();
    char identifier[16];
    for (uint32_t i = 0; i < 900; i++) {
        snprintf(identifier, sizeof identifier, "n%u", i);
        JuiComponent row = component(surface, identifier);
        jui_component_put(&tables, &row);
    }
    for (uint32_t i = 0; i < 900; i += 2) {
        snprintf(identifier, sizeof identifier, "n%u", i);
        jui_component_remove(&tables, surface, text(identifier));
    }
    uint32_t found = 0;
    for (uint32_t i = 1; i < 900; i += 2) {
        snprintf(identifier, sizeof identifier, "n%u", i);
        found += jui_component_find(&tables, surface, text(identifier)) != jui_row_none;
    }
    CHECK_EQ_U64(test, found, 450);
}

static void same_id_on_two_surfaces(ctest_t *test) {
    uint32_t first = surface_zero();
    uint32_t second = 0;
    CHECK_EQ_U64(test, jui_surface_create(&tables, text("side"), text(""), &second), jui_tables_ok);
    JuiComponent one = component(first, "root");
    JuiComponent two = component(second, "root");
    jui_component_put(&tables, &one);
    jui_component_put(&tables, &two);
    CHECK(test, jui_component_find(&tables, first, text("root")) != jui_component_find(&tables, second, text("root")));
    jui_surface_delete(&tables, first);
    CHECK_EQ_U64(test, jui_tables_rows_used(&tables), 1);
    CHECK(test, jui_component_find(&tables, second, text("root")) != jui_row_none);
}

static void surface_rules(ctest_t *test) {
    uint32_t surface = surface_zero();
    uint32_t other = 0;
    CHECK_EQ_U64(test, jui_surface_create(&tables, text("main"), text(""), &other), jui_tables_exists);
    CHECK_EQ_U64(test, jui_surface_create(&tables, text("x"), text("urn:unknown"), &other), jui_tables_unknown_catalog);
    CHECK_EQ_U64(test, jui_surface_find(&tables, text("main")), surface);
    JuiComponent orphan = component(3, "a");
    CHECK_EQ_U64(test, jui_component_put(&tables, &orphan), jui_tables_invalid);
}

static void children_list_and_template(ctest_t *test) {
    uint8_t list[] = {'l', 1, 0, 0, 0, 'a', 2, 0, 0, 0, 'b', 'c'};
    uint8_t templated[] = {'t', 4, 0, 0, 0, 'r', 'o', 'w', 's', 6, 0, 0, 0, '/', 'i', 't', 'e', 'm', 's'};
    JuiBytes children = {list, sizeof list};
    uint32_t offset = 0;
    JuiBytes identifier = {0, 0};
    JuiBytes path = {0, 0};
    CHECK(test, jui_children_next(children, &offset, &identifier) && identifier.length == 1);
    CHECK(test, jui_children_next(children, &offset, &identifier) && identifier.length == 2);
    CHECK(test, !jui_children_next(children, &offset, &identifier));
    JuiBytes template_children = {templated, sizeof templated};
    CHECK(test, jui_children_template(template_children, &identifier, &path) && path.length == 6);
}

static void leaf_update_marks_only_bound_rows(ctest_t *test) {
    uint32_t surface = surface_zero();
    static uint8_t first_code[32];
    static uint8_t second_code[32];
    static JuiComponent name;
    static JuiComponent total;
    static JuiComponent label;
    name = component(surface, "name");
    name.slots[0] = path_code("/user/name", first_code);
    total = component(surface, "total");
    total.slots[1] = path_code("/cart/total", second_code);
    label = component(surface, "label");
    label.slots[0] = text("static");
    jui_component_put(&tables, &name);
    jui_component_put(&tables, &total);
    jui_component_put(&tables, &label);
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, surface, text("/cart/total")), 1);
    CHECK(test, jui_component_dirty(&tables, jui_component_find(&tables, surface, text("total"))));
    CHECK(test, !jui_component_dirty(&tables, jui_component_find(&tables, surface, text("name"))));
    CHECK(test, !jui_component_dirty(&tables, jui_component_find(&tables, surface, text("label"))));
    CHECK_EQ_U64(test, jui_tables_mark(&tables, surface, text("/")), 2);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, surface, text("/user/nickname")), 0);
}

static void template_path_marks_list(ctest_t *test) {
    uint32_t surface = surface_zero();
    uint8_t templated[] = {'t', 4, 0, 0, 0, 'r', 'o', 'w', 's', 6, 0, 0, 0, '/', 'i', 't', 'e', 'm', 's'};
    JuiComponent list = component(surface, "list");
    JuiBytes children = {templated, sizeof templated};
    list.children = children;
    jui_component_put(&tables, &list);
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, surface, text("/items/4/name")), 1);
    (void)scratch;
}

CTEST_SUITE("tables",
            { "insert_find_update_remove", insert_find_update_remove },
            { "cap_and_cap_plus_one", cap_and_cap_plus_one },
            { "removal_keeps_probe_chains", removal_keeps_probe_chains },
            { "same_id_on_two_surfaces", same_id_on_two_surfaces },
            { "surface_rules", surface_rules },
            { "children_list_and_template", children_list_and_template },
            { "leaf_update_marks_only_bound_rows", leaf_update_marks_only_bound_rows },
            { "template_path_marks_list", template_path_marks_list })
