#include <stddef.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root = 0,
    slot_plain = 1,
    slot_plain_label = 2,
    slot_local = 3,
    slot_local_label = 4,
    slot_open = 5,
    slot_open_label = 6,
    slot_long = 7,
    slot_long_label = 8,
    slot_short = 9,
    slot_short_label = 10,
    slot_form = 11,
    slot_form_label = 12,
    slot_normal = 13,
    slot_normal_label = 14,
    local_catalog = 1,
    local_hash = 0x10ca1,
    view_width = 360,
    view_height = 640,
    second_us = 1000000,
    ms_us = 1000,
    full_field_bytes = 4096,
    field_count = 4
};

static const char *const form_paths[field_count] = {"/form/a", "/form/b", "/form/c", "/form/d"};
static const char *const local_texts[] = {"ping"};
static const char long_path[] = "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char short_path[] = "/busy";

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program_buf[256];
static char large_text[full_field_bytes + 1];
static uint32_t local_calls;

static uint32_t ping_call(SdkNode node) {
    (void)node;
    local_calls++;
    return 1;
}

static const SdkFunction local_functions[] = {{0, ping_call}};
static const SdkPackage local_package = {.abi_hash = sdk_abi_hash, .catalog_hash = local_hash, .function_count = 1, .functions = local_functions,
                                         .text_count = 1, .texts = local_texts};

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static JuiBytes flag_program(void) {
    records_program_reset(&writer);
    records_program_emit(&writer, records_op_true, 0, 0);
    return (JuiBytes){program_buf, records_program_finish(&writer, program_buf, sizeof program_buf)};
}

static JuiBytes open_url_program(void) {
    records_program_reset(&writer);
    text_op(records_op_string, "functionCall");
    text_op(records_op_string, "url");
    text_op(records_op_string, "https://example.org");
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "openUrl");
    records_program_resolve(&writer, 0, RECORDS_NONE);
    records_program_emit(&writer, records_op_object, 1, 0);
    return (JuiBytes){program_buf, records_program_finish(&writer, program_buf, sizeof program_buf)};
}

static bool add_button(uint32_t slot, uint32_t label_slot, const char *name, bool busy_on_press) {
    bool applied = kit_component(&engine, slot, name, "Button") == jui_apply_ok;
    applied = applied && kit_component(&engine, label_slot, "lbl", "Text") == jui_apply_ok;
    applied = applied && kit_text(&engine, label_slot, "text", name) == jui_apply_ok;
    applied = applied && kit_child_at(&engine, slot, "child", label_slot) == jui_apply_ok;
    if (busy_on_press) {
        applied = applied && kit_program(&engine, slot, "juiBusyOnPress", flag_program()) == jui_apply_ok;
    }
    return applied;
}

static void step_frame(ctest_t *test, uint64_t time) {
    CHECK_EQ_U64(test, kit_tick(&engine, time), jui_apply_ok);
    jui_engine_frame(&engine);
}

static bool is_busy(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            uint32_t flags = engine.frame.a11y[i].flags;
            return (flags & sdk_a11y_busy) != 0 && (flags & sdk_a11y_disabled) != 0;
        }
    }
    return false;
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

static bool all_zero(const uint8_t *bytes, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }
    return true;
}

static void setup_guards_page(ctest_t *test) {
    local_calls = 0;
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_viewport(&engine, view_width, view_height), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_catalog(&engine, local_catalog, "https://example.org/local.json", local_hash), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &local_package), jui_package_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    CHECK(test, add_button(slot_normal, slot_normal_label, "normal", false));
    CHECK(test, add_button(slot_plain, slot_plain_label, "plain", true));
    CHECK(test, add_button(slot_local, slot_local_label, "local", true));
    CHECK(test, add_button(slot_open, slot_open_label, "open", true));
    CHECK(test, add_button(slot_form, slot_form_label, "form", true));
    CHECK_EQ_U64(test, kit_action(&engine, slot_normal, "normal", ""), jui_apply_ok);
    CHECK_EQ_U64(test, kit_call(&engine, slot_local, &(KitCall){local_catalog, "ping", 0, 0}), jui_apply_ok);
    CHECK_EQ_U64(test, kit_program(&engine, slot_open, "action", open_url_program()), jui_apply_ok);
    CHECK_EQ_U64(test, kit_action(&engine, slot_form, "send", "/form"), jui_apply_ok);
    const uint32_t kids[] = {slot_normal, slot_plain, slot_local, slot_open, slot_form};
    CHECK_EQ_U64(test, kit_children(&engine, slot_root, kids, sizeof kids / sizeof kids[0]), jui_apply_ok);
    step_frame(test, second_us);
    jui_engine_outbox_clear(&engine);
}

static void unsent_buttons_do_not_await(ctest_t *test) {
    setup_guards_page(test);
    tap_slot(test, slot_normal, second_us);
    CHECK_EQ_U64(test, engine.action_count, 1);
    jui_engine_outbox_clear(&engine);
    tap_slot(test, slot_plain, second_us + 100 * ms_us);
    CHECK_EQ_U64(test, engine.action_count, 0);
    CHECK(test, !is_busy(slot_plain));
    tap_slot(test, slot_local, second_us + 200 * ms_us);
    CHECK_EQ_U64(test, local_calls, 1);
    CHECK_EQ_U64(test, engine.action_count, 0);
    CHECK(test, !is_busy(slot_local));
    tap_slot(test, slot_open, second_us + 300 * ms_us);
    CHECK_EQ_U64(test, engine.action_count, 0);
    CHECK(test, !is_busy(slot_open));
}

static void full_outbox_does_not_await(ctest_t *test) {
    setup_guards_page(test);
    memset(large_text, 'x', full_field_bytes);
    large_text[full_field_bytes] = '\0';
    for (uint32_t i = 0; i < field_count; i++) {
        CHECK_EQ_U64(test, kit_data_text(&engine, form_paths[i], large_text), jui_apply_ok);
    }
    step_frame(test, engine.clock + jui_shown_us);
    tap_slot(test, slot_form, engine.clock + jui_shown_us);
    CHECK_EQ_U64(test, engine.action_count, 0);
    CHECK(test, !is_busy(slot_form));
    CHECK_EQ_U64(test, kit_data_text(&engine, form_paths[field_count - 1], ""), jui_apply_ok);
    step_frame(test, engine.clock + jui_shown_us);
    tap_slot(test, slot_form, engine.clock + jui_shown_us);
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, is_busy(slot_form));
}

static void setup_path_page(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, kit_viewport(&engine, view_width, view_height), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine), jui_apply_ok);
    CHECK_EQ_U64(test, kit_component(&engine, slot_root, "root", "Column"), jui_apply_ok);
    CHECK(test, add_button(slot_long, slot_long_label, "long", true));
    CHECK(test, add_button(slot_short, slot_short_label, "short", true));
    CHECK_EQ_U64(test, kit_action(&engine, slot_long, "long", ""), jui_apply_ok);
    CHECK_EQ_U64(test, kit_action(&engine, slot_short, "short", ""), jui_apply_ok);
    CHECK_EQ_U64(test, kit_bound(&engine, slot_long, "juiBusy", long_path), jui_apply_ok);
    CHECK_EQ_U64(test, kit_bound(&engine, slot_short, "juiBusy", short_path), jui_apply_ok);
    const uint32_t kids[] = {slot_long, slot_short};
    CHECK_EQ_U64(test, kit_children(&engine, slot_root, kids, 2), jui_apply_ok);
    step_frame(test, second_us);
    jui_engine_outbox_clear(&engine);
}

static void check_tail_zero(ctest_t *test, size_t length) {
    const uint8_t *raw = (const uint8_t *)&engine.awaits.entries[0];
    size_t start = offsetof(JuiAwait, path) + length;
    CHECK(test, all_zero(raw + start, sizeof(JuiAwait) - start));
}

static void reused_slot_zeros_stale_path_and_padding(ctest_t *test) {
    setup_path_page(test);
    memset(&engine.awaits.entries[0], 0xA5, sizeof engine.awaits.entries[0]);
    tap_slot(test, slot_long, second_us);
    CHECK_EQ_U64(test, engine.awaits.entries[0].length, sizeof long_path - 1);
    check_tail_zero(test, sizeof long_path - 1);
    CHECK_EQ_U64(test, kit_data_flag(&engine, long_path, 0), jui_apply_ok);
    step_frame(test, engine.clock + jui_shown_us);
    CHECK_EQ_U64(test, engine.awaits.count, 0);
    tap_slot(test, slot_short, engine.clock + jui_shown_us);
    CHECK_EQ_U64(test, engine.awaits.entries[0].length, sizeof short_path - 1);
    check_tail_zero(test, sizeof short_path - 1);
    memset(&engine.awaits, 0xA5, sizeof engine.awaits);
    jui_engine_init(&engine);
    CHECK(test, all_zero((const uint8_t *)&engine.awaits, sizeof engine.awaits));
}

CTEST_SUITE("busy_on_press_guards",
            { "unsent_buttons_do_not_await", unsent_buttons_do_not_await },
            { "full_outbox_does_not_await", full_outbox_does_not_await },
            { "reused_slot_zeros_stale_path_and_padding", reused_slot_zeros_stale_path_and_padding })
