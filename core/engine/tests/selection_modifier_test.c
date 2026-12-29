#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_list,
    slot_item,
    slot_group,
    item_count = 4,
    nested_rows = 3,
    draw_cap = 64,
    key_down = records_key_named_base + records_named_arrow_down,
    key_shift = records_key_named_base + records_named_shift,
    key_control = records_key_named_base + records_named_control,
    key_alt = records_key_named_base + records_named_alt,
    key_meta = records_key_named_base + records_named_meta,
    key_f5 = records_key_named_base + records_named_f5,
    key_a = 'a',
    key_x = 'x'
};

typedef struct {
    uint32_t count;
    JuiDraw draws[draw_cap];
} DrawCopy;

static JuiEngine engine;
static DrawCopy before;

static const uint32_t bare_modifiers[] = {key_control, key_shift, key_alt, key_meta};
static const uint32_t modifier_bits[] = {records_modifier_control, records_modifier_shift, records_modifier_alt, records_modifier_meta};

static void put_list(void) {
    char path[32];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    for (uint32_t i = 0; i < item_count; i++) {
        snprintf(path, sizeof path, "/items/%u/id", i);
        kit_data_number(&engine, path, 10 + i);
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_component(&engine, slot_list, "root", "List");
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_bound(&engine, slot_list, "juiSelection", "/picked");
    kit_text(&engine, slot_list, "juiSelectionMode", "multiple");
    jui_engine_frame(&engine);
}

static uint32_t row_node(uint32_t index) {
    return engine.frame.first[kit_node_of(&engine, slot_list)] + index;
}

static uint32_t row_top(uint32_t index) {
    return sdk_top(engine.frame.point[row_node(index)]) + 2;
}

static uint32_t picked_count(void) {
    const uint8_t text[] = "/picked";
    uint32_t list = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){text, sizeof text - 1});
    return jui_data_count(&engine.data, list);
}

static void save_draws(DrawCopy *copy) {
    copy->count = engine.frame.draw_count <= draw_cap ? engine.frame.draw_count : draw_cap;
    memcpy(copy->draws, engine.frame.draws, copy->count * sizeof copy->draws[0]);
}

static bool same_draws(const DrawCopy *copy) {
    if (engine.frame.draw_count != copy->count) {
        return false;
    }
    return memcmp(engine.frame.draws, copy->draws, copy->count * sizeof copy->draws[0]) == 0;
}

static uint32_t ring_count(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_rect && engine.frame.draws[i].style == sdk_box_focus_ring) {
            count++;
        }
    }
    return count;
}

static uint32_t ring_node(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_rect && engine.frame.draws[i].style == sdk_box_focus_ring) {
            return engine.frame.draws[i].node;
        }
    }
    return jui_row_none;
}

static void click_mod(uint32_t left, uint32_t top, uint32_t modifiers) {
    static _Alignas(8) uint8_t buffer[128];
    static uint32_t sequence = 20000;
    uint32_t phases[2] = {records_pointer_down, records_pointer_up};
    for (uint32_t i = 0; i < 2; i++) {
        RecordsWriter writer;
        records_writer_open(&writer, buffer, sizeof buffer, sequence++);
        RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
        record->phase = phases[i];
        record->pos_x = (int32_t)left * jui_pointer_unit;
        record->pos_y = (int32_t)top * jui_pointer_unit;
        record->modifiers = modifiers;
        record->time = engine.clock;
        uint32_t length = records_writer_finish(&writer);
        JuiApplyStatus status = jui_engine_apply(&engine, (JuiBytes){buffer, length});
        (void)status;
    }
}

static void bare_modifiers_keep_draws_and_arrow_down_shows_ring(ctest_t *test) {
    put_list();
    CHECK_EQ_U64(test, kit_click(&engine, 5, row_top(0)), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 0);
    CHECK(test, engine.frame.draw_count <= draw_cap);
    save_draws(&before);
    for (uint32_t i = 0; i < sizeof bare_modifiers / sizeof bare_modifiers[0]; i++) {
        CHECK_EQ_U64(test, kit_key(&engine, bare_modifiers[i], modifier_bits[i]), jui_apply_ok);
        jui_engine_frame(&engine);
        CHECK(test, same_draws(&before));
        CHECK_EQ_U64(test, kit_key(&engine, bare_modifiers[i], 0), jui_apply_ok);
        jui_engine_frame(&engine);
        CHECK(test, same_draws(&before));
    }
    CHECK_EQ_U64(test, kit_key(&engine, key_down, 0), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 1);
    CHECK_EQ_U64(test, ring_node(), row_node(1));
}

static void control_alone_keeps_existing_ring(ctest_t *test) {
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    kit_key(&engine, key_down, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 1);
    CHECK_EQ_U64(test, ring_node(), row_node(1));
    save_draws(&before);
    kit_key(&engine, key_control, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK(test, same_draws(&before));
    CHECK_EQ_U64(test, ring_count(), 1);
    CHECK_EQ_U64(test, ring_node(), row_node(1));
}

static void control_a_selects_all_and_shows_ring(ctest_t *test) {
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    kit_key(&engine, key_control, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 0);
    kit_key(&engine, key_a, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), item_count);
    CHECK_EQ_U64(test, ring_count(), 1);
}

static void shift_arrow_down_shows_ring_only_on_arrow(ctest_t *test) {
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    save_draws(&before);
    kit_key(&engine, key_shift, records_modifier_shift);
    jui_engine_frame(&engine);
    CHECK(test, same_draws(&before));
    CHECK_EQ_U64(test, ring_count(), 0);
    kit_key(&engine, key_down, records_modifier_shift);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 2);
    CHECK_EQ_U64(test, ring_count(), 1);
    CHECK_EQ_U64(test, ring_node(), row_node(1));
}

static void control_click_adds_row_without_ring(ctest_t *test) {
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    kit_key(&engine, key_control, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 0);
    uint32_t top = row_top(2);
    click_mod(5, top, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 2);
    CHECK_EQ_U64(test, ring_count(), 0);
}

static void other_keys_keep_showing_ring(ctest_t *test) {
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    kit_key(&engine, key_f5, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 1);
    put_list();
    kit_click(&engine, 5, row_top(0));
    jui_engine_frame(&engine);
    kit_key(&engine, key_x, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ring_count(), 1);
}

static void put_nested_group(uint32_t index, const char *key, const char *prefix) {
    char path[48];
    char value[8];
    snprintf(path, sizeof path, "/g/%u/id", index);
    kit_data_text(&engine, path, key);
    snprintf(path, sizeof path, "/g/%u/picked", index);
    kit_data_container(&engine, path, records_value_array);
    for (uint32_t row = 0; row < nested_rows; row++) {
        snprintf(path, sizeof path, "/g/%u/rows/%u/id", index, row);
        snprintf(value, sizeof value, "%s%u", prefix, row);
        kit_data_text(&engine, path, value);
        snprintf(path, sizeof path, "/g/%u/rows/%u/t", index, row);
        kit_data_text(&engine, path, value);
    }
}

static void nested_list_modifiers_keep_draws(ctest_t *test) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 300, 480);
    kit_data_container(&engine, "/g", records_value_array);
    put_nested_group(0, "g0", "a");
    put_nested_group(1, "g1", "b");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "t");
    kit_component(&engine, slot_group, "group", "List");
    kit_template(&engine, slot_group, slot_item, "rows");
    kit_bound(&engine, slot_group, "juiSelection", "picked");
    kit_text(&engine, slot_group, "juiSelectionMode", "multiple");
    kit_component(&engine, slot_list, "root", "List");
    kit_template(&engine, slot_list, slot_group, "/g");
    jui_engine_frame(&engine);
    uint32_t group = engine.frame.first[kit_node_of(&engine, slot_list)];
    uint32_t row = engine.frame.first[group] + 1;
    kit_click(&engine, 20, sdk_top(engine.frame.point[row]) + 2);
    jui_engine_frame(&engine);
    save_draws(&before);
    for (uint32_t i = 0; i < sizeof bare_modifiers / sizeof bare_modifiers[0]; i++) {
        kit_key(&engine, bare_modifiers[i], modifier_bits[i]);
        jui_engine_frame(&engine);
        CHECK(test, same_draws(&before));
    }
}

CTEST_SUITE("selection_modifier",
            { "bare_modifiers_keep_draws_and_arrow_down_shows_ring", bare_modifiers_keep_draws_and_arrow_down_shows_ring },
            { "control_alone_keeps_existing_ring", control_alone_keeps_existing_ring },
            { "control_a_selects_all_and_shows_ring", control_a_selects_all_and_shows_ring },
            { "shift_arrow_down_shows_ring_only_on_arrow", shift_arrow_down_shows_ring_only_on_arrow },
            { "control_click_adds_row_without_ring", control_click_adds_row_without_ring },
            { "other_keys_keep_showing_ring", other_keys_keep_showing_ring },
            { "nested_list_modifiers_keep_draws", nested_list_modifiers_keep_draws })
