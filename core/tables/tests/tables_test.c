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
    JuiDefinition definition = {surface, slot, jui_catalog_basic, kind, slot == 0, slot};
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
    uint32_t key = 0;
    children[0] = jui_children_tag_list;
    memcpy(children + 1, &key, 4);
    memcpy(children + 5, &count, 4);
    memcpy(children + 9, slots, count * 4);
    JuiBytes bytes = {children, 9 + count * 4};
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

static JuiBytes slots_of(const uint32_t *slots, uint32_t count) {
    JuiBytes bytes = {0, count * 4};
    memcpy(&bytes.bytes, &slots, sizeof slots);
    return bytes;
}

static uint32_t child_of(uint32_t row, uint32_t position) {
    uint32_t slot = jui_row_none;
    return jui_children_at(jui_component_field(&tables, row, jui_field_children), position, &slot) ? slot : jui_row_none;
}

static void children_locations_keep_each_other(ctest_t *test) {
    static const uint32_t trigger[] = {5};
    static const uint32_t content[] = {6};
    static const uint32_t other[] = {8, 9};
    uint8_t buffer[64];
    JuiChildBuffer space = {buffer, sizeof buffer};
    fresh();
    uint32_t row = define(0, 1, 0);
    CHECK_EQ_U64(test, jui_children_merge(&tables, row, (JuiChildLocation){1, slots_of(trigger, 1)}, space), jui_tables_ok);
    CHECK_EQ_U64(test, jui_children_merge(&tables, row, (JuiChildLocation){2, slots_of(content, 1)}, space), jui_tables_ok);
    CHECK_EQ_U64(test, jui_children_count(jui_component_field(&tables, row, jui_field_children)), 2);
    CHECK_EQ_U64(test, child_of(row, 0), 5);
    CHECK_EQ_U64(test, child_of(row, 1), 6);
    CHECK_EQ_U64(test, jui_children_merge(&tables, row, (JuiChildLocation){1, slots_of(other, 2)}, space), jui_tables_ok);
    CHECK_EQ_U64(test, child_of(row, 0), 8);
    CHECK_EQ_U64(test, child_of(row, 1), 9);
    CHECK_EQ_U64(test, child_of(row, 2), 6);
    JuiChildBuffer small = {buffer, 12};
    CHECK_EQ_U64(test, jui_children_merge(&tables, row, (JuiChildLocation){3, slots_of(other, 2)}, small), jui_tables_full);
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

static void surface_metadata_kept(ctest_t *test) {
    static const uint8_t extensions[] = "extensions";
    JuiBytes metadata = {extensions, sizeof extensions - 1};
    jui_tables_init(&tables);
    CHECK_EQ_U64(test, jui_surface_set_metadata(&tables, 2, metadata), jui_tables_missing);
    jui_surface_create(&tables, 2, jui_catalog_basic);
    CHECK_EQ_U64(test, jui_surface_metadata(&tables, 2).length, 0);
    CHECK_EQ_U64(test, jui_surface_set_metadata(&tables, 2, metadata), jui_tables_ok);
    define(2, 0, 2);
    JuiBytes kept = jui_surface_metadata(&tables, 2);
    CHECK_EQ_U64(test, kept.length, metadata.length);
    CHECK(test, kept.bytes != NULL && memcmp(kept.bytes, extensions, metadata.length) == 0);
    jui_surface_delete(&tables, 2);
    jui_surface_create(&tables, 2, jui_catalog_basic);
    CHECK_EQ_U64(test, jui_surface_metadata(&tables, 2).length, 0);
}

static void every_slot_and_the_extra_fields(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 3, 1);
    CHECK(test, jui_field_count <= 32);
    for (uint32_t field = 0; field < jui_field_count; field++) {
        CHECK_EQ_U64(test, jui_component_set(&tables, row, field, string_program("value")), jui_tables_ok);
    }
    CHECK(test, jui_component_field(&tables, row, sdk_slot_count - 1).length > 0);
    CHECK(test, jui_component_field(&tables, row, jui_field_accessibility).length > 0);
    CHECK(test, jui_component_field(&tables, row, sdk_slot_weight).length > 0);
}

static void rows_found_by_id(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 9, 1);
    define(0, 4, 1);
    CHECK_EQ_U64(test, jui_component_named(&tables, 0, 9), row);
    CHECK_EQ_U64(test, jui_component_named(&tables, 1, 9), jui_row_none);
    CHECK_EQ_U64(test, jui_component_named(&tables, 0, 77), jui_row_none);
    CHECK(test, jui_tables_hash((JuiBytes){(const uint8_t *)"grid", 4}) != jui_tables_hash((JuiBytes){(const uint8_t *)"grie", 4}));
}

static void children_fit_checks_invalid_and_missing_block(ctest_t *test) {
    static const uint32_t incoming[] = {2, 3};
    static const uint32_t bad_slot[] = {records_cap_component};
    static const uint8_t ragged[] = {1, 2, 3};
    static uint8_t blob[jui_row_arena_capacity];
    static uint8_t scratch[512];
    JuiChildBuffer buffer = {scratch, sizeof scratch};
    fresh();
    uint32_t row = define(0, 1, 0);
    jui_arena_drop(&tables.arena, row);
    CHECK_EQ_U64(test, jui_children_fit(&tables, row, (JuiChildLocation){1, {ragged, 3}}, buffer), jui_tables_invalid);
    CHECK_EQ_U64(test, jui_children_fit(&tables, row, (JuiChildLocation){1, slots_of(bad_slot, 1)}, buffer), jui_tables_missing);
    JuiChildLocation location = {1, slots_of(incoming, 2)};
    JuiBytes fit_meta = {blob, jui_row_arena_capacity - 8 - 36 - 24};
    CHECK_EQ_U64(test, jui_surface_set_metadata(&tables, 0, fit_meta), jui_tables_ok);
    CHECK_EQ_U64(test, jui_children_fit(&tables, row, location, buffer), jui_tables_ok);
    JuiBytes over_meta = {blob, fit_meta.length + 4};
    CHECK_EQ_U64(test, jui_surface_set_metadata(&tables, 0, over_meta), jui_tables_ok);
    CHECK_EQ_U64(test, jui_children_fit(&tables, row, location, buffer), jui_tables_full);
}

static uint32_t next_random(uint32_t *seed) {
    uint32_t state = *seed;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    *seed = state;
    return state;
}

static bool ref_program_related(JuiBytes prog, JuiBytes path) {
    uint32_t position = 0;
    JuiBytes bound = {0, 0};
    while (jui_expr_next_path(prog, &position, &bound)) {
        bool absolute = bound.length > 0 && bound.bytes[0] == '/';
        if (!absolute || jui_data_paths_related(bound, path)) {
            return true;
        }
    }
    return false;
}

static bool ref_row_related(uint32_t row, uint32_t surface, JuiBytes path) {
    if (jui_component_slot_id(&tables, row) == jui_row_none || jui_component_surface(&tables, row) != surface) {
        return false;
    }
    uint32_t slot = 0;
    JuiBytes list = {0, 0};
    if (jui_children_template(jui_component_field(&tables, row, jui_field_children), &slot, &list)) {
        return true;
    }
    for (uint32_t field = 0; field < sdk_slot_count; field++) {
        if (ref_program_related(jui_component_field(&tables, row, field), path)) {
            return true;
        }
    }
    return false;
}

static uint32_t ref_mark_check(ctest_t *test, uint32_t surface, JuiBytes path) {
    static uint8_t wanted[jui_row_cap];
    uint32_t expected = 0;
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        wanted[row] = ref_row_related(row, surface, path) ? 1 : 0;
        expected += wanted[row];
    }
    jui_tables_clean(&tables);
    uint32_t actual = jui_tables_mark(&tables, surface, path);
    CHECK_EQ_U64(test, actual, expected);
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        CHECK_EQ_U64(test, jui_component_dirty(&tables, row) ? 1 : 0, wanted[row]);
    }
    return actual;
}

static void format_row_path(char *out, uint32_t slot) {
    static const char prefix[] = "/status/row";
    uint32_t len = (uint32_t)strlen(prefix);
    memcpy(out, prefix, len);
    out[len] = (char)('0' + (slot / 100));
    out[len + 1] = (char)('0' + ((slot / 10) % 10));
    out[len + 2] = (char)('0' + (slot % 10));
    out[len + 3] = '\0';
}

static void index_visits_only_bound_rows_of_512(ctest_t *test) {
    char path_buf[32];
    fresh();
    uint32_t bound_rows[3];
    for (uint32_t slot = 0; slot < jui_row_cap; slot++) {
        uint32_t row = define(0, slot, 0);
        CHECK(test, row != jui_row_none);
        if (slot < 3) {
            bound_rows[slot] = row;
            CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program("/status/label")), jui_tables_ok);
        } else {
            format_row_path(path_buf, slot);
            CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program(path_buf)), jui_tables_ok);
        }
    }
    jui_tables_clean(&tables);
    uint32_t marked = jui_tables_mark(&tables, 0, text("/status/label"));
    CHECK_EQ_U64(test, marked, 3);
    CHECK_EQ_U64(test, tables.bind.overflows, 0);
    CHECK_EQ_U64(test, tables.bind.fallbacks, 0);
    CHECK(test, tables.bind.last_visited <= 3);
    for (uint32_t i = 0; i < 3; i++) {
        CHECK(test, jui_component_dirty(&tables, bound_rows[i]));
    }
}

static void random_update_step(ctest_t *test, uint32_t pick, const char *const *paths, uint32_t path_count) {
    uint32_t row = define(pick % 3, (pick >> 4) % 160, 0);
    CHECK(test, row != jui_row_none);
    uint32_t action = (pick >> 12) % 6;
    uint32_t field = (pick >> 16) % 4;
    if (action == 0) {
        CHECK_EQ_U64(test, jui_component_set(&tables, row, field, string_program("lit")), jui_tables_ok);
    } else if (action == 1) {
        CHECK_EQ_U64(test, jui_component_set(&tables, row, jui_field_children, child_template(1, "/items")), jui_tables_ok);
    } else {
        CHECK_EQ_U64(test, jui_component_set(&tables, row, field, path_program(paths[(pick >> 20) % path_count])), jui_tables_ok);
    }
}

static void index_matches_full_scan_on_random_tables(ctest_t *test) {
    static const char *const paths[] = {
        "/a", "/a/b", "/a/b/c", "/a/c", "/b", "/b/0", "/b/1", "/b/10",
        "//a//b/", "/", "relative", "/x/y/z", "/x/y", "/user/name", "/user/names"
    };
    const uint32_t path_count = sizeof paths / sizeof paths[0];
    uint32_t seed = 0x51a7c3d1u;
    jui_tables_init(&tables);
    for (uint32_t surface = 0; surface < 3; surface++) {
        CHECK_EQ_U64(test, jui_surface_create(&tables, surface, jui_catalog_basic), jui_tables_ok);
    }
    for (uint32_t step = 0; step < 600; step++) {
        random_update_step(test, next_random(&seed), paths, path_count);
        if (step % 5 == 0) {
            uint32_t qpick = next_random(&seed);
            ref_mark_check(test, qpick % 3, text(paths[(qpick >> 4) % path_count]));
        }
    }
    for (uint32_t i = 0; i < 60; i++) {
        uint32_t qpick = next_random(&seed);
        ref_mark_check(test, qpick % 3, text(paths[(qpick >> 4) % path_count]));
    }
}

static void index_overflow_falls_back_to_full_scan(ctest_t *test) {
    char path_buf[32];
    fresh();
    jui_surface_create(&tables, 1, jui_catalog_basic);
    for (uint32_t slot = 0; slot < 300; slot++) {
        uint32_t row = define(0, slot, 0);
        CHECK(test, row != jui_row_none);
        path_buf[0] = '/';
        path_buf[1] = (char)('a' + (slot % 26));
        path_buf[2] = '/';
        path_buf[3] = (char)('a' + ((slot / 26) % 26));
        path_buf[4] = '/';
        path_buf[5] = 'c';
        path_buf[6] = '/';
        path_buf[7] = 'd';
        path_buf[8] = '\0';
        CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program(path_buf)), jui_tables_ok);
    }
    CHECK(test, tables.bind.overflows > 0);
    uint32_t before = tables.bind.fallbacks;
    ref_mark_check(test, 0, text("/a"));
    CHECK_EQ_U64(test, tables.bind.fallbacks, before + 1);
    jui_surface_delete(&tables, 0);
    CHECK_EQ_U64(test, tables.bind.unindexed, 0);
    uint32_t row = define(1, 500, 0);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program("/ok/val")), jui_tables_ok);
    before = tables.bind.fallbacks;
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 1, text("/ok/val")), 1);
    CHECK_EQ_U64(test, tables.bind.fallbacks, before);
}

static void index_updates_on_property_change_and_delete(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 10, 0);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program("/alpha/x")), jui_tables_ok);
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/alpha")), 1);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/beta")), 0);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program("/beta/y")), jui_tables_ok);
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/alpha")), 0);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/beta/y/z")), 1);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, string_program("static")), jui_tables_ok);
    jui_tables_clean(&tables);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/beta")), 0);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program("/gamma")), jui_tables_ok);
    jui_surface_delete(&tables, 0);
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/gamma")), 0);
}

static void index_finds_every_row_of_a_full_table(ctest_t *test) {
    char path_buf[32];
    fresh();
    for (uint32_t slot = 0; slot < jui_row_cap; slot++) {
        uint32_t row = define(0, slot, 0);
        CHECK(test, row != jui_row_none);
        format_row_path(path_buf, slot);
        CHECK_EQ_U64(test, jui_component_set(&tables, row, 0, path_program(path_buf)), jui_tables_ok);
    }
    CHECK_EQ_U64(test, tables.bind.overflows, 0);
    for (uint32_t slot = 0; slot < jui_row_cap; slot++) {
        format_row_path(path_buf, slot);
        CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text(path_buf)), 1);
    }
}

static void template_row_is_indexed_without_overflow(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 5, 0);
    CHECK_EQ_U64(test, jui_component_set(&tables, row, jui_field_children, child_template(1, "/items")), jui_tables_ok);
    CHECK_EQ_U64(test, tables.bind.overflows, 0);
    CHECK_EQ_U64(test, tables.bind.unindexed, 0);
    jui_tables_clean(&tables);
    uint32_t before = tables.bind.fallbacks;
    CHECK_EQ_U64(test, jui_tables_mark(&tables, 0, text("/items")), 1);
    CHECK_EQ_U64(test, tables.bind.fallbacks, before);
}

static void row_map_holds_the_last_slot_and_row(ctest_t *test) {
    fresh();
    uint32_t last = jui_row_none;
    for (uint32_t slot = 0; slot < jui_row_cap; slot++) {
        last = define(0, records_cap_component - 1 - slot, 0);
    }
    CHECK_EQ_U64(test, last, jui_row_cap - 1);
    CHECK_EQ_U64(test, jui_component_row(&tables, records_cap_component - jui_row_cap), jui_row_cap - 1);
    CHECK_EQ_U64(test, jui_component_row(&tables, records_cap_component - 1), 0);
    CHECK_EQ_U64(test, jui_component_row(&tables, 0), jui_row_none);
    CHECK_EQ_U64(test, jui_component_row(&tables, records_cap_component), jui_row_none);
}

static void touch_marks_a_row_dirty(ctest_t *test) {
    fresh();
    uint32_t row = define(0, 5, 0);
    jui_tables_clean(&tables);
    CHECK(test, !jui_component_dirty(&tables, row));
    jui_component_touch(&tables, row);
    CHECK(test, jui_component_dirty(&tables, row));
    jui_tables_clean(&tables);
    CHECK(test, !jui_component_dirty(&tables, row));
    jui_component_touch(&tables, jui_row_none);
    CHECK(test, !jui_component_dirty(&tables, row));
}

CTEST_SUITE("tables",
            { "every_slot_and_the_extra_fields", every_slot_and_the_extra_fields },
            { "rows_found_by_id", rows_found_by_id },
            { "surface_rules", surface_rules },
            { "fields_set_and_redefine", fields_set_and_redefine },
            { "cap_and_cap_plus_one", cap_and_cap_plus_one },
            { "children_fit_checks_invalid_and_missing_block", children_fit_checks_invalid_and_missing_block },
            { "children_list_and_template", children_list_and_template },
            { "children_locations_keep_each_other", children_locations_keep_each_other },
            { "marks_follow_bindings", marks_follow_bindings },
            { "moving_a_slot_between_surfaces", moving_a_slot_between_surfaces },
            { "surface_metadata_kept", surface_metadata_kept },
            { "index_visits_only_bound_rows_of_512", index_visits_only_bound_rows_of_512 },
            { "index_matches_full_scan_on_random_tables", index_matches_full_scan_on_random_tables },
            { "index_overflow_falls_back_to_full_scan", index_overflow_falls_back_to_full_scan },
            { "index_updates_on_property_change_and_delete", index_updates_on_property_change_and_delete },
            { "index_finds_every_row_of_a_full_table", index_finds_every_row_of_a_full_table },
            { "template_row_is_indexed_without_overflow", template_row_is_indexed_without_overflow },
            { "row_map_holds_the_last_slot_and_row", row_map_holds_the_last_slot_and_row },
            { "touch_marks_a_row_dirty", touch_marks_a_row_dirty })
