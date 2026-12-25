#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root = 0,
    slot_pay = 1,
    slot_pay_label = 2,
    slot_send = 3,
    slot_send_label = 4,
    slot_long = 5,
    slot_long_label = 6,
    slot_other_root = 10,
    slot_other_text = 11,
    surface_other = 1,
    view_width = 360,
    view_height = 480,
    second_us = 1000000,
    ms_us = 1000
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program_buf[256];
static uint8_t raw_buf[256];
static RecordsWriter raw_writer;

static JuiBytes flag_program(uint32_t value) {
    records_program_reset(&writer);
    records_program_emit(&writer, value != 0 ? records_op_true : records_op_false, 0, 0);
    return (JuiBytes){program_buf, records_program_finish(&writer, program_buf, sizeof program_buf)};
}

static bool add_button(uint32_t slot, uint32_t label_slot, const char *name, const char *busy_path) {
    bool applied = kit_component(&engine, slot, name, "Button") == jui_apply_ok;
    applied = applied && kit_component(&engine, label_slot, "lbl", "Text") == jui_apply_ok;
    applied = applied && kit_text(&engine, label_slot, "text", name) == jui_apply_ok;
    applied = applied && kit_child_at(&engine, slot, "child", label_slot) == jui_apply_ok;
    applied = applied && kit_action(&engine, slot, name, "") == jui_apply_ok;
    applied = applied && kit_program(&engine, slot, "juiBusyOnPress", flag_program(1)) == jui_apply_ok;
    if (busy_path != 0) {
        applied = applied && kit_bound(&engine, slot, "juiBusy", busy_path) == jui_apply_ok;
    }
    return applied;
}

static void step_frame(ctest_t *test, uint64_t time) {
    CHECK_EQ_U64(test, kit_tick(&engine, time), jui_apply_ok);
    jui_engine_frame(&engine);
}

static void setup_page(ctest_t *test, const char *long_path) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_viewport(&engine, view_width, view_height), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_flag(&engine, "/run/busy", 0), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    CHECK(test, add_button(slot_pay, slot_pay_label, "pay", "/run/busy"));
    CHECK(test, add_button(slot_send, slot_send_label, "send", 0));
    uint32_t kids[3] = {slot_pay, slot_send, slot_long};
    uint32_t count = 2;
    if (long_path != 0) {
        CHECK(test, add_button(slot_long, slot_long_label, "long", long_path));
        count = 3;
    }
    CHECK_EQ_U64(test, kit_children(&engine, slot_root, kids, count), jui_apply_ok);
    step_frame(test, second_us);
    jui_engine_outbox_clear(&engine);
}

static uint32_t a11y_flags_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return engine.frame.a11y[i].flags;
        }
    }
    return 0;
}

static bool is_busy(uint32_t slot) {
    uint32_t flags = a11y_flags_of(slot);
    return (flags & sdk_a11y_busy) != 0 && (flags & sdk_a11y_disabled) != 0;
}

static void tap_slot(ctest_t *test, uint32_t slot, uint64_t time) {
    uint32_t node = kit_node_of(&engine, slot);
    CHECK(test, node != UINT32_MAX);
    if (node == UINT32_MAX) {
        return;
    }
    uint32_t left = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2;
    uint32_t top = sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2;
    CHECK_EQ_U64(test, kit_click_at(&engine, (KitPlace){left, top, time}), jui_apply_ok);
    step_frame(test, time);
}

static void bound_ends_only_on_related_writes(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, is_busy(slot_pay));
    CHECK_EQ_U64(test, kit_data_text(&engine, "/clock", "1"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_flag(&engine, "/run/busy2", 0), jui_apply_ok);
    CHECK_EQ_U64(test, kit_text(&engine, slot_pay_label, "text", "pay again"), jui_apply_ok);
    step_frame(test, second_us + 2500 * ms_us);
    CHECK(test, is_busy(slot_pay));
    jui_engine_outbox_clear(&engine);
    tap_slot(test, slot_pay, second_us + 2600 * ms_us);
    CHECK_EQ_U64(test, engine.action_count, 0);
    CHECK_EQ_U64(test, kit_data_flag(&engine, "/run/busy", 0), jui_apply_ok);
    step_frame(test, second_us + 2616 * ms_us);
    CHECK(test, !is_busy(slot_pay));
}

static void bound_ends_on_parent_child_and_delete(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    CHECK_EQ_U64(test, kit_data_container(&engine, "/run", records_value_object), jui_apply_ok);
    step_frame(test, second_us + 100 * ms_us);
    CHECK(test, !is_busy(slot_pay));
    tap_slot(test, slot_pay, second_us + 400 * ms_us);
    CHECK(test, is_busy(slot_pay));
    CHECK_EQ_U64(test, kit_data_flag(&engine, "/run/busy/nested", 1), jui_apply_ok);
    step_frame(test, second_us + 500 * ms_us);
    CHECK(test, !is_busy(slot_pay));
    tap_slot(test, slot_pay, second_us + 800 * ms_us);
    CHECK(test, is_busy(slot_pay));
    CHECK_EQ_U64(test, kit_data_delete(&engine, "/run/busy"), jui_apply_ok);
    step_frame(test, second_us + 900 * ms_us);
    CHECK(test, !is_busy(slot_pay));
}

static bool add_other_surface(void) {
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 900);
    RecordsSurfaceCreate *create = records_writer_start(&raw_writer, records_kind_surface_create, 0);
    create->surface = surface_other;
    create->catalog = 0;
    create->surface_id = records_writer_tail(&raw_writer, "other", 5);
    bool applied = kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
    engine.surface = kit_surface;
    return applied;
}

static bool write_other_surface(void) {
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 901);
    RecordsDataWrite *write = records_writer_start(&raw_writer, records_kind_data_write, 0);
    write->surface = surface_other;
    write->value = records_value_number;
    write->number = 1;
    write->path = records_writer_tail(&raw_writer, "/x", 2);
    return kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
}

static void unbound_waits_one_second_and_ignores_other_surface(ctest_t *test) {
    setup_page(test, 0);
    CHECK(test, add_other_surface());
    step_frame(test, second_us);
    tap_slot(test, slot_send, second_us);
    CHECK(test, is_busy(slot_send));
    CHECK(test, write_other_surface());
    step_frame(test, second_us + 1500 * ms_us);
    CHECK(test, is_busy(slot_send));
    CHECK_EQ_U64(test, kit_data_text(&engine, "/clock", "1"), jui_apply_ok);
    step_frame(test, second_us + 1600 * ms_us);
    CHECK(test, !is_busy(slot_send));
    tap_slot(test, slot_send, second_us + 2000 * ms_us);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/clock", "2"), jui_apply_ok);
    step_frame(test, second_us + 2999 * ms_us);
    CHECK(test, is_busy(slot_send));
    step_frame(test, second_us + 3000 * ms_us);
    CHECK(test, !is_busy(slot_send));
}

static void timeout_and_long_path_and_component_write(ctest_t *test) {
    const char *long_path = "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    setup_page(test, long_path);
    tap_slot(test, slot_pay, second_us);
    step_frame(test, second_us + 9999 * ms_us);
    CHECK(test, is_busy(slot_pay));
    step_frame(test, second_us + 10000 * ms_us);
    CHECK(test, !is_busy(slot_pay));
    tap_slot(test, slot_long, second_us + 10100 * ms_us);
    CHECK(test, is_busy(slot_long));
    CHECK_EQ_U64(test, kit_text(&engine, slot_send_label, "text", "send2"), jui_apply_ok);
    step_frame(test, second_us + 11100 * ms_us);
    CHECK(test, !is_busy(slot_long));
}

static void unseen_focus_does_not_await(ctest_t *test) {
    setup_page(test, 0);
    uint32_t node = kit_node_of(&engine, slot_pay);
    uint32_t left = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2;
    uint32_t top = sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2;
    CHECK_EQ_U64(test, kit_pointer_at(&engine, records_pointer_down, (KitPlace){left, top, second_us}), jui_apply_ok);
    engine.focus.keyboard = jui_focus_unseen;
    CHECK_EQ_U64(test, kit_pointer_at(&engine, records_pointer_up, (KitPlace){left, top, second_us}), jui_apply_ok);
    step_frame(test, second_us);
    CHECK_EQ_U64(test, engine.awaits.count, 0);
    CHECK(test, !is_busy(slot_pay));
}

static void delete_surface_forgets_awaits(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    CHECK_EQ_U64(test, engine.awaits.count, 1);
    CHECK(test, kit_delete(&engine) == jui_apply_ok);
    step_frame(test, second_us + 100 * ms_us);
    CHECK(test, !jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    CHECK_EQ_U64(test, engine.awaits.count, 0);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    CHECK(test, add_button(slot_pay, slot_pay_label, "pay", "/run/busy"));
    uint32_t kids[1] = {slot_pay};
    CHECK_EQ_U64(test, kit_children(&engine, slot_root, kids, 1), jui_apply_ok);
    step_frame(test, second_us + 200 * ms_us);
    CHECK(test, !is_busy(slot_pay));
}

static void overflow_drops_oldest(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_viewport(&engine, view_width, view_height), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    uint32_t kids[jui_await_cap + 1];
    for (uint32_t i = 0; i <= jui_await_cap; i++) {
        kids[i] = 10 + i * 2;
        CHECK(test, add_button(kids[i], kids[i] + 1, "btn", 0));
    }
    CHECK_EQ_U64(test, kit_children(&engine, slot_root, kids, jui_await_cap + 1), jui_apply_ok);
    step_frame(test, second_us);
    for (uint32_t i = 0; i <= jui_await_cap; i++) {
        tap_slot(test, kids[i], second_us + i * 10 * ms_us);
    }
    CHECK_EQ_U64(test, engine.awaits.count, jui_await_cap);
    CHECK(test, !is_busy(kids[0]));
    CHECK(test, is_busy(kids[jui_await_cap]));
}

static bool component_on(uint32_t surface, uint32_t slot, const char *name, const char *type) {
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 910);
    RecordsComponent *record = records_writer_start(&raw_writer, records_kind_component, 0);
    record->surface = surface;
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = records_writer_tail(&raw_writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&raw_writer, type, (uint32_t)strlen(type));
    return kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
}

static bool text_on(uint32_t surface, uint32_t slot, const char *words) {
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 911);
    RecordsProperty *record = records_writer_start(&raw_writer, records_kind_property, 0);
    record->surface = surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = records_writer_tail(&raw_writer, "text", 4);
    record->text = records_writer_tail(&raw_writer, words, (uint32_t)strlen(words));
    return kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
}

static bool child_on(uint32_t surface, uint32_t parent, const char *location, uint32_t child) {
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 912);
    RecordsChildren *record = records_writer_start(&raw_writer, records_kind_children, 0);
    record->surface = surface;
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = records_writer_tail(&raw_writer, location, (uint32_t)strlen(location));
    record->list = records_writer_tail(&raw_writer, &child, sizeof child);
    return kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
}

static uint32_t action_program(const char *name) {
    records_program_reset(&writer);
    records_program_text(&writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&writer, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_text(&writer, records_op_string, (const uint8_t *)"context", 7);
    records_program_text(&writer, records_op_string, (const uint8_t *)"total", 5);
    records_program_text(&writer, records_op_path, (const uint8_t *)"", 0);
    records_program_emit(&writer, records_op_object, 1, 0);
    records_program_emit(&writer, records_op_object, 2, 0);
    return records_program_finish(&writer, program_buf, sizeof program_buf);
}

static bool action_on(uint32_t surface, uint32_t slot, const char *name) {
    uint32_t length = action_program(name);
    records_writer_open(&raw_writer, raw_buf, sizeof raw_buf, 913);
    RecordsProperty *record = records_writer_start(&raw_writer, records_kind_property, 0);
    record->surface = surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_program;
    record->flags |= records_property_event;
    record->key_name = records_writer_tail(&raw_writer, "action", 6);
    record->text = records_writer_tail(&raw_writer, program_buf, length);
    return kit_raw(&engine, raw_buf, records_writer_finish(&raw_writer)) == jui_apply_ok;
}

static void plain_button_on_other(ctest_t *test) {
    CHECK(test, component_on(surface_other, slot_other_root, "root", "Column"));
    CHECK(test, component_on(surface_other, slot_pay, "pay", "Button"));
    CHECK(test, component_on(surface_other, slot_other_text, "lbl", "Text"));
    CHECK(test, text_on(surface_other, slot_other_text, "other"));
    CHECK(test, child_on(surface_other, slot_pay, "child", slot_other_text));
    CHECK(test, action_on(surface_other, slot_pay, "other"));
    CHECK(test, child_on(surface_other, slot_other_root, "children", slot_pay));
}

static void redefined_slot_clears_await(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    CHECK(test, add_button(slot_pay, slot_pay_label, "pay", "/run/busy"));
    step_frame(test, second_us + 100 * ms_us);
    CHECK(test, is_busy(slot_pay));
    CHECK_EQ_U64(test, kit_component(&engine, slot_pay, "pay", "Text"), jui_apply_ok);
    CHECK(test, add_button(slot_pay, slot_pay_label, "pay", "/run/busy"));
    step_frame(test, second_us + 200 * ms_us);
    CHECK(test, !is_busy(slot_pay));
    tap_slot(test, slot_pay, second_us + 300 * ms_us);
    CHECK(test, is_busy(slot_pay));
    CHECK_EQ_U64(test, kit_component(&engine, slot_pay, "other", "Button"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_child_at(&engine, slot_pay, "child", slot_pay_label), jui_apply_ok);
    step_frame(test, second_us + 400 * ms_us);
    CHECK(test, !is_busy(slot_pay));
}

static void reused_slot_on_other_surface_clears_await(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    CHECK(test, is_busy(slot_pay));
    CHECK(test, add_other_surface());
    plain_button_on_other(test);
    engine.surface = surface_other;
    step_frame(test, second_us + 100 * ms_us);
    CHECK_EQ_U64(test, engine.awaits.count, 0);
    CHECK(test, !is_busy(slot_pay));
    jui_engine_outbox_clear(&engine);
    tap_slot(test, slot_pay, second_us + 600 * ms_us);
    CHECK_EQ_U64(test, engine.action_count, 1);
}

static void early_answer_clears_wake(ctest_t *test) {
    setup_page(test, 0);
    tap_slot(test, slot_pay, second_us);
    step_frame(test, second_us + 10 * ms_us);
    CHECK(test, is_busy(slot_pay));
    CHECK(test, jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), second_us + 10001 * ms_us);
    CHECK_EQ_U64(test, kit_data_flag(&engine, "/run/busy", 0), jui_apply_ok);
    step_frame(test, second_us + 216 * ms_us);
    CHECK(test, !is_busy(slot_pay));
    CHECK(test, !jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

CTEST_SUITE("busy_on_press",
            { "bound_ends_only_on_related_writes", bound_ends_only_on_related_writes },
            { "bound_ends_on_parent_child_and_delete", bound_ends_on_parent_child_and_delete },
            { "unbound_waits_one_second_and_ignores_other_surface", unbound_waits_one_second_and_ignores_other_surface },
            { "timeout_and_long_path_and_component_write", timeout_and_long_path_and_component_write },
            { "unseen_focus_does_not_await", unseen_focus_does_not_await },
            { "delete_surface_forgets_awaits", delete_surface_forgets_awaits },
            { "overflow_drops_oldest", overflow_drops_oldest },
            { "redefined_slot_clears_await", redefined_slot_clears_await },
            { "reused_slot_on_other_surface_clears_await", reused_slot_on_other_surface_clears_await },
            { "early_answer_clears_wake", early_answer_clears_wake })
