#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_late,
    slot_spare,
    slot_overflow = jui_row_cap,
    other_surface = kit_surface + 1,
    kept_state = 7,
    list_first = 1,
    list_second = 2,
    arena_block_head = 2 * sizeof(uint32_t),
    empty_row_bytes = arena_block_head + sizeof(uint32_t),
    meta_headroom = arena_block_head + 2 * empty_row_bytes + sizeof(uint32_t)
};

static JuiEngine engine;
static JuiTables saved_tables;
static _Alignas(8) uint8_t record_buffer[256];
static uint8_t arena_filler[jui_row_arena_capacity];

static void early_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_first, slot_late};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_first, "first", "Text");
    kit_text(&engine, slot_first, "text", "first");
    jui_engine_frame(&engine);
}

static void a_child_not_yet_defined_holds_its_place(ctest_t *test) {
    early_screen();
    uint32_t late = jui_component_row(&engine.tables, slot_late);
    CHECK(test, late != jui_row_none);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, late), jui_kind_pending);
    CHECK(test, kit_node_of(&engine, slot_late) != jui_row_none);
    CHECK(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_late)]) > 0);
}

static void the_definition_upgrades_the_placeholder_in_place(ctest_t *test) {
    early_screen();
    uint32_t late = jui_component_row(&engine.tables, slot_late);
    uint32_t node = kit_node_of(&engine, slot_late);
    jui_component_set_state(&engine.tables, late, kept_state);
    kit_component(&engine, slot_late, "late", "Text");
    kit_text(&engine, slot_late, "text", "late");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_late), late);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, late), jui_basic_text);
    CHECK_EQ_U64(test, jui_component_state(&engine.tables, late), kept_state);
    CHECK_EQ_U64(test, kit_node_of(&engine, slot_late), node);
}

static JuiBytes write_raw_children(uint32_t parent, uint32_t key, const void *list, uint32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, record_buffer, sizeof record_buffer, 1);
    RecordsChildren *record = records_writer_start(&writer, records_kind_children, 0);
    record->surface = kit_surface;
    record->component = parent;
    record->template = RECORDS_NONE;
    record->key = key;
    record->list = records_writer_tail(&writer, list, length);
    JuiBytes bytes = {record_buffer, records_writer_finish(&writer)};
    return bytes;
}

static JuiBytes write_children_record(uint32_t parent, uint32_t key, const uint32_t *children, uint32_t count) {
    return write_raw_children(parent, key, children, count * (uint32_t)sizeof(*children));
}

static void save_tables(void) {
    memcpy(&saved_tables, &engine.tables, sizeof saved_tables);
}

static void check_unchanged(ctest_t *test) {
    CHECK_EQ_U64(test, memcmp(&engine.tables, &saved_tables, sizeof saved_tables), 0);
}

static uint32_t base_screen_with_first(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_viewport(&engine, 400, 300), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_first, "first", "Text"), jui_apply_ok);
    uint32_t initial[] = {slot_first};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, initial, 1)), jui_apply_ok);
    jui_tables_clean(&engine.tables);
    return jui_component_row(&engine.tables, slot_root);
}

static void a_pending_child_past_capacity_reports_full(ctest_t *test) {
    base_screen_with_first(test);
    for (uint32_t i = slot_first + 1; i + 1 < jui_row_cap; i++) {
        CHECK_EQ_U64(test, kit_component(&engine, i, "item", "Text"), jui_apply_ok);
    }
    jui_tables_clean(&engine.tables);
    save_tables();
    uint32_t overflow[] = {slot_overflow, slot_overflow + 1};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, overflow, 2)), jui_apply_full);
    check_unchanged(test);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_overflow), jui_row_none);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_overflow + 1), jui_row_none);
}

static uint32_t fill_metadata_for(ctest_t *test, uint32_t root_row, JuiChildLocation location) {
    uint32_t room = jui_row_arena_capacity - jui_arena_used(&engine.tables.arena);
    uint32_t start = room > meta_headroom ? room - meta_headroom : 0;
    JuiBytes filler = {arena_filler, start};
    CHECK_EQ_U64(test, jui_surface_set_metadata(&engine.tables, kit_surface, filler), jui_tables_ok);
    JuiChildBuffer scratch = {engine.payload, jui_payload_bytes};
    while (filler.length + 4 <= sizeof arena_filler && jui_children_fit(&engine.tables, root_row, location, scratch) == jui_tables_ok) {
        filler.length += 4;
        CHECK_EQ_U64(test, jui_surface_set_metadata(&engine.tables, kit_surface, filler), jui_tables_ok);
    }
    return filler.length;
}

static void arena_nearly_full_with_free_rows_leaves_tables_unchanged(ctest_t *test) {
    uint32_t root_row = base_screen_with_first(test);
    uint32_t incoming[] = {slot_late, slot_spare};
    JuiChildLocation location = {list_first, {(const uint8_t *)incoming, sizeof incoming}};
    fill_metadata_for(test, root_row, location);
    JuiArenaResize none = {jui_arena_none, 0};
    CHECK(test, jui_arena_fits(&engine.tables.arena, 1, sizeof(uint32_t), none));
    CHECK(test, jui_tables_rows_used(&engine.tables) + 2 < jui_row_cap);
    jui_tables_clean(&engine.tables);
    save_tables();
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 2)), jui_apply_full);
    check_unchanged(test);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_late), jui_row_none);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_spare), jui_row_none);
}

static void exact_row_boundary_defines_all_pending_children(ctest_t *test) {
    base_screen_with_first(test);
    for (uint32_t i = slot_first + 1; i + 2 < jui_row_cap; i++) {
        CHECK_EQ_U64(test, kit_component(&engine, i, "item", "Text"), jui_apply_ok);
    }
    CHECK_EQ_U64(test, jui_tables_rows_used(&engine.tables), jui_row_cap - 2);
    uint32_t incoming[] = {slot_overflow, slot_overflow + 1};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 2)), jui_apply_ok);
    CHECK_EQ_U64(test, jui_tables_rows_used(&engine.tables), jui_row_cap);
    CHECK(test, jui_component_row(&engine.tables, slot_overflow) != jui_row_none);
    CHECK(test, jui_component_row(&engine.tables, slot_overflow + 1) != jui_row_none);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, jui_component_row(&engine.tables, slot_overflow)), jui_kind_pending);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, jui_component_row(&engine.tables, slot_overflow + 1)), jui_kind_pending);
}

static void check_live_fullness(ctest_t *test, uint32_t root_row) {
    CHECK(test, jui_component_row(&engine.tables, slot_late) != jui_row_none);
    CHECK(test, jui_component_row(&engine.tables, slot_spare) != jui_row_none);
    CHECK_EQ_U64(test, jui_arena_used(&engine.tables.arena), jui_row_arena_capacity);
    JuiArenaResize none = {jui_arena_none, 0};
    CHECK(test, !jui_arena_fits(&engine.tables.arena, 1, sizeof(uint32_t), none));
    uint32_t extra[] = {slot_overflow};
    JuiChildLocation one_more = {list_second, {(const uint8_t *)extra, sizeof extra}};
    JuiChildBuffer scratch = {engine.payload, jui_payload_bytes};
    CHECK_EQ_U64(test, jui_children_fit(&engine.tables, root_row, one_more, scratch), jui_tables_full);
}

static void check_exact_and_over(ctest_t *test, uint32_t root_row) {
    uint32_t incoming[] = {slot_late, slot_spare};
    JuiChildLocation location = {list_first, {(const uint8_t *)incoming, sizeof incoming}};
    uint32_t over = fill_metadata_for(test, root_row, location);
    jui_tables_clean(&engine.tables);
    save_tables();
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 2)), jui_apply_full);
    check_unchanged(test);
    JuiBytes exact = {arena_filler, over - 4};
    CHECK_EQ_U64(test, jui_surface_set_metadata(&engine.tables, kit_surface, exact), jui_tables_ok);
    JuiChildBuffer scratch = {engine.payload, jui_payload_bytes};
    CHECK_EQ_U64(test, jui_children_fit(&engine.tables, root_row, location, scratch), jui_tables_ok);
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 2)), jui_apply_ok);
    check_live_fullness(test, root_row);
}

static void exact_arena_boundary_defines_all_pending_children(ctest_t *test) {
    uint32_t root_row = base_screen_with_first(test);
    CHECK_EQ_U64(test, kit_text(&engine, slot_root, "justify", "center"), jui_apply_ok);
    check_exact_and_over(test, root_row);
}

static void exact_arena_boundary_with_varied_parent_properties(ctest_t *test) {
    uint32_t root_row = base_screen_with_first(test);
    CHECK_EQ_U64(test, kit_text(&engine, slot_root, "justify", "spaceBetween"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_text(&engine, slot_root, "align", "stretch"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_accessibility(&engine, slot_root, "main", "Primary column with multiple properties"), jui_apply_ok);
    check_exact_and_over(test, root_row);
}

static void a_children_list_not_multiple_of_four_is_malformed(ctest_t *test) {
    static const uint8_t ragged[] = {1, 2, 3};
    base_screen_with_first(test);
    save_tables();
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_raw_children(slot_root, list_first, ragged, sizeof ragged)), jui_apply_malformed);
    check_unchanged(test);
}

static void an_out_of_range_child_next_to_a_valid_one_is_refused(ctest_t *test) {
    base_screen_with_first(test);
    save_tables();
    uint32_t incoming[] = {slot_late, records_cap_component};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 2)), jui_apply_integrity);
    check_unchanged(test);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_late), jui_row_none);
}

static void a_freed_child_in_another_list_is_counted_before_merge(ctest_t *test) {
    base_screen_with_first(test);
    uint32_t second[] = {slot_late};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_second, second, 1)), jui_apply_ok);
    CHECK_EQ_U64(test, jui_surface_create(&engine.tables, other_surface, jui_catalog_basic), jui_tables_ok);
    JuiDefinition moved = {other_surface, slot_late, jui_catalog_basic, jui_kind_pending, false, 0};
    uint32_t moved_row = jui_row_none;
    CHECK_EQ_U64(test, jui_component_define(&engine.tables, &moved, &moved_row), jui_tables_ok);
    jui_surface_delete(&engine.tables, other_surface);
    for (uint32_t i = slot_spare; i < jui_row_cap; i++) {
        CHECK_EQ_U64(test, kit_component(&engine, i, "item", "Text"), jui_apply_ok);
    }
    jui_tables_clean(&engine.tables);
    save_tables();
    uint32_t incoming[] = {slot_overflow};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, write_children_record(slot_root, list_first, incoming, 1)), jui_apply_full);
    check_unchanged(test);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_late), jui_row_none);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_overflow), jui_row_none);
}

CTEST_SUITE("pending",
            { "a_child_not_yet_defined_holds_its_place", a_child_not_yet_defined_holds_its_place },
            { "the_definition_upgrades_the_placeholder_in_place", the_definition_upgrades_the_placeholder_in_place },
            { "a_pending_child_past_capacity_reports_full", a_pending_child_past_capacity_reports_full },
            { "arena_nearly_full_with_free_rows_leaves_tables_unchanged", arena_nearly_full_with_free_rows_leaves_tables_unchanged },
            { "exact_row_boundary_defines_all_pending_children", exact_row_boundary_defines_all_pending_children },
            { "exact_arena_boundary_defines_all_pending_children", exact_arena_boundary_defines_all_pending_children },
            { "exact_arena_boundary_with_varied_parent_properties", exact_arena_boundary_with_varied_parent_properties },
            { "a_children_list_not_multiple_of_four_is_malformed", a_children_list_not_multiple_of_four_is_malformed },
            { "an_out_of_range_child_next_to_a_valid_one_is_refused", an_out_of_range_child_next_to_a_valid_one_is_refused },
            { "a_freed_child_in_another_list_is_counted_before_merge", a_freed_child_in_another_list_is_counted_before_merge })
