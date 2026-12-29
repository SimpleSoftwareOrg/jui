#include "ctest/ctest.h"
#include "packages/pos/pos.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    pos_keypad = 0, pos_keypad_value = 0, pos_keypad_max = 2, pos_keypad_action = 3,
    pos_keypad_label = 4, pos_keypad_currency = 5, pos_keypad_locale = 6,
    basic_slot = 0, pos_slot = 1, slot_root = 0, slot_pad = 1, slot_fill = 2,
    view_width = 320, view_height = 480, buffer_bytes = 512,
    key_seven = 0, key_delete = pos_key_delete, key_ok = pos_key_ok,
    step_ms = 100, us_per_ms = 1000
};

static const uint64_t base_wall = 1766000000000ULL;

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char pos_id[] = "io.github.simplesoftwareorg.jui.pos.v1";

static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program_bytes[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint64_t now_us;

static RecordsSpan span_of(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void end_record(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    (void)jui_engine_apply(&engine, bytes);
}

static void *open_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void put_catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *record = open_record(records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = span_of(name);
    end_record();
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = slot;
    record->catalog = basic_slot;
    record->type = RECORDS_NONE;
    record->component_id = span_of(name);
    record->type_name = span_of(type);
    end_record();
}

static void add_pos(uint32_t slot, const char *name, uint32_t kind) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = slot;
    record->catalog = pos_slot;
    record->type = kind;
    record->component_id = span_of(name);
    end_record();
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = span_of("children");
    record->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof(uint32_t));
    end_record();
}

static void set_text(uint32_t slot, uint32_t key, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = span_of(text);
    end_record();
}

static void set_bound(uint32_t slot, uint32_t key, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program_bytes, buffer_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program_bytes, length);
    end_record();
}

static void set_action(uint32_t slot, const char *name) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_emit(&program_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program_writer, program_bytes, buffer_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = pos_keypad_action;
    record->value = records_value_program;
    record->flags |= records_property_event;
    record->text = records_writer_tail(&writer, program_bytes, length);
    end_record();
}

static void put_number(const char *path, double value) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_number;
    record->path = span_of(path);
    record->number = value;
    end_record();
}

static void send_frame(uint32_t millis) {
    now_us = (uint64_t)millis * us_per_ms;
    RecordsFrame *record = open_record(records_kind_frame);
    record->time = now_us;
    record->wall = base_wall + millis;
    end_record();
    jui_engine_frame(&engine);
}

static void send_pointer(uint32_t phase, SdkPoint point, uint32_t buttons) {
    RecordsPointer *record = open_record(records_kind_pointer);
    record->phase = phase;
    record->pos_x = (int32_t)sdk_left(point) * jui_pointer_unit;
    record->pos_y = (int32_t)sdk_top(point) * jui_pointer_unit;
    record->time = now_us;
    record->buttons = buttons;
    end_record();
}

static void setup_surface(void) {
    jui_engine_init(&engine);
    sequence = 0;
    now_us = 0;
    put_catalog(basic_slot, basic_id, 0);
    put_catalog(pos_slot, pos_id, pos_package()->catalog_hash);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = basic_slot;
    surface->surface_id = span_of("main");
    end_record();
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = view_width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    end_record();
    (void)jui_engine_register(&engine, pos_package());
}

static void setup_pad(double initial, const char *currency, bool bound) {
    uint32_t kids[] = {slot_pad};
    setup_surface();
    add_basic(slot_root, "root", "Column");
    add_pos(slot_pad, "pad", pos_keypad);
    set_children(slot_root, kids, 1);
    if (bound) {
        set_bound(slot_pad, pos_keypad_value, "/v");
    }
    set_text(slot_pad, pos_keypad_label, "Amount");
    if (currency != 0) {
        set_text(slot_pad, pos_keypad_currency, currency);
        set_text(slot_pad, pos_keypad_locale, "en-GB");
    }
    set_action(slot_pad, "ok");
    put_number("/v", initial);
    send_frame(0);
}

static uint32_t node_for(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return 0;
}

static bool is_button_box(uint32_t style) {
    uint32_t box = style & ((1U << sdk_variant_shift) - 1);
    return box == sdk_box_button || box == sdk_box_button_primary;
}

static SdkPoint key_center(uint32_t key) {
    uint32_t node = node_for(slot_pad);
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && is_button_box(draw->style)) {
            if (count == key) {
                return sdk_point(sdk_left(draw->point) + sdk_width(draw->size) / 2, sdk_top(draw->point) + sdk_height(draw->size) / 2);
            }
            count++;
        }
    }
    return 0;
}

static double data_value(void) {
    uint32_t root = jui_data_root(&engine.data, 0);
    uint32_t node = jui_data_find_raw(&engine.data, root, (const uint8_t *)"/v", 2);
    return node != jui_data_none ? jui_number_to_double(jui_data_number(&engine.data, node)) : -1;
}

static uint32_t action_count(void) {
    JuiBytes out = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < out.length;) {
        const RecordsHeader *header = (const void *)(out.bytes + offset);
        count += header->kind == records_kind_action ? 1 : 0;
        offset += header->length;
    }
    return count;
}

static bool a11y_value_is(const char *expected) {
    uint32_t node = node_for(slot_pad);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            size_t len = strlen(expected);
            const uint8_t *got = engine.frame.text + engine.frame.a11y[i].value_offset;
            return engine.frame.a11y[i].value_length == len && memcmp(got, expected, len) == 0;
        }
    }
    return false;
}

static void hold_frames(uint32_t from_ms, uint32_t to_ms) {
    for (uint32_t millis = from_ms; millis <= to_ms; millis += step_ms) {
        send_frame(millis);
    }
}

static void touch_hold_deletes_all_and_undoes_in_one_step(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 400);
    CHECK(test, data_value() == 12345);
    send_frame(500);
    CHECK(test, data_value() == 1234);
    send_frame(700);
    CHECK(test, data_value() == 123);
    send_frame(900);
    CHECK(test, data_value() == 12);
    send_frame(1100);
    CHECK(test, data_value() == 1);
    send_frame(1300);
    CHECK(test, data_value() == 0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    hold_frames(1400, 1500);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(1500);
    CHECK(test, data_value() == 0);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 12345);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, 0) & jui_history_can_undo, 0);
}

static void second_press_after_hold_starts_fresh(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 700);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(700);
    CHECK(test, data_value() == 123);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(2000);
    CHECK(test, data_value() == 123);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(2100);
    CHECK(test, data_value() == 12);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 123);
}

static void short_press_takes_one_digit(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 300);
    CHECK(test, data_value() == 12345);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(300);
    CHECK(test, data_value() == 1234);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 12345);
}

static void mouse_hold_one_second_gives_twelve(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, 0);
    send_frame(0);
    hold_frames(100, 1000);
    CHECK(test, data_value() == 12);
    send_pointer(records_pointer_up, spot, 0);
    send_frame(1000);
    CHECK(test, data_value() == 12);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 12345);
}

static void digit_and_ok_do_not_repeat(ctest_t *test) {
    setup_pad(12, 0, true);
    SdkPoint seven = key_center(key_seven);
    send_pointer(records_pointer_down, seven, records_button_touch);
    send_frame(0);
    hold_frames(100, 1500);
    CHECK(test, data_value() == 12);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    send_pointer(records_pointer_up, seven, records_button_touch);
    send_frame(1500);
    CHECK(test, data_value() == 127);
    SdkPoint confirm = key_center(key_ok);
    send_pointer(records_pointer_down, confirm, records_button_touch);
    send_frame(1600);
    hold_frames(1700, 3100);
    CHECK_EQ_U64(test, action_count(), 0);
    send_pointer(records_pointer_up, confirm, records_button_touch);
    send_frame(3100);
    CHECK_EQ_U64(test, action_count(), 1);
}

static void pointer_at(uint32_t phase, SdkPoint point, uint32_t buttons, uint32_t millis) {
    now_us = (uint64_t)millis * us_per_ms;
    send_pointer(phase, point, buttons);
}

static void hold_until_123(ctest_t *test, SdkPoint spot, uint32_t end_ms) {
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, end_ms);
    if (end_ms == 500) {
        pointer_at(records_pointer_move, sdk_point(sdk_left(spot) + 1, sdk_top(spot)), records_button_touch, 510);
        hold_frames(600, 800);
    }
    CHECK(test, data_value() == 123);
}

static void check_lift(ctest_t *test, SdkPoint up_at, uint32_t up_ms) {
    hold_frames(1200, 1500);
    CHECK(test, data_value() == 123);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    pointer_at(records_pointer_up, up_at, records_button_touch, up_ms);
    send_frame(up_ms);
    CHECK(test, data_value() == 123 && jui_frame_undo(&engine, 0) && data_value() == 12345);
}

static void slide_off_stops_and_lift_changes_nothing(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    SdkPoint away = sdk_point(view_width - 10, view_height - 5);
    hold_until_123(test, spot, 700);
    pointer_at(records_pointer_move, away, records_button_touch, 700);
    hold_frames(700, 1100);
    check_lift(test, away, 1500);
    setup_pad(12345, 0, true);
    hold_until_123(test, spot, 500);
    pointer_at(records_pointer_move, away, records_button_touch, 810);
    hold_frames(900, 1100);
    pointer_at(records_pointer_move, spot, records_button_touch, 1210);
    check_lift(test, spot, 1510);
}

static void hold_when_kept_words_are_full(ctest_t *test) {
    static const char *const names[jui_kept_cap] = {"f0", "f1", "f2", "f3"};
    uint32_t kids[1 + jui_kept_cap] = {slot_pad};
    setup_surface();
    add_basic(slot_root, "root", "Column");
    add_pos(slot_pad, "pad", pos_keypad);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        kids[1 + i] = slot_fill + i;
        add_basic(slot_fill + i, names[i], "Text");
    }
    set_children(slot_root, kids, 1 + jui_kept_cap);
    set_bound(slot_pad, pos_keypad_value, "/v");
    put_number("/v", 12345);
    send_frame(0);
    jui_frame_enter(&engine);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        CHECK_EQ_U64(test, sdk_set_word(node_for(slot_fill + i), 0, i + 1), 1);
    }
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 1500);
    CHECK(test, data_value() == 0);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(1500);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 12345);
}

static void currency_readout_follows_each_step(ctest_t *test) {
    setup_pad(12345, "EUR", true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "123.45"));
    hold_frames(100, 500);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "12.34"));
    hold_frames(600, 700);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "1.23"));
    hold_frames(800, 900);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "0.12"));
    hold_frames(1000, 1100);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "0.01"));
    hold_frames(1200, 1300);
    CHECK(test, a11y_value_is("\xE2\x82\xAC" "0.00"));
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(1300);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 12345);
}

static void put_string(const char *path, const char *text) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_string;
    record->path = span_of(path);
    record->text = span_of(text);
    end_record();
}

static void external_change_and_readonly_hold(ctest_t *test) {
    setup_pad(12345, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 300);
    put_number("/v", 6789);
    send_frame(400);
    send_frame(500);
    CHECK(test, data_value() == 678);
    send_pointer(records_pointer_up, spot, records_button_touch);
    send_frame(500);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_value() == 6789);
    setup_pad(0, 0, true);
    put_string("/v", "abc");
    send_frame(0);
    spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    hold_frames(100, 1000);
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, jui_data_find_raw(&engine.data, jui_data_root(&engine.data, 0), (const uint8_t *)"/v", 2)), jui_kind_string);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static void unbound_and_zero_do_not_wake(ctest_t *test) {
    setup_pad(0, 0, true);
    SdkPoint spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    hold_frames(100, 1000);
    CHECK(test, data_value() == 0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    setup_pad(12345, 0, false);
    spot = key_center(key_delete);
    send_pointer(records_pointer_down, spot, records_button_touch);
    send_frame(0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    hold_frames(100, 1000);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

CTEST_SUITE("pos_hold",
            { "touch_hold_deletes_all_and_undoes_in_one_step", touch_hold_deletes_all_and_undoes_in_one_step },
            { "short_press_takes_one_digit", short_press_takes_one_digit },
            { "mouse_hold_one_second_gives_twelve", mouse_hold_one_second_gives_twelve },
            { "digit_and_ok_do_not_repeat", digit_and_ok_do_not_repeat },
            { "slide_off_stops_and_lift_changes_nothing", slide_off_stops_and_lift_changes_nothing },
            { "hold_when_kept_words_are_full", hold_when_kept_words_are_full },
            { "currency_readout_follows_each_step", currency_readout_follows_each_step },
            { "external_change_and_readonly_hold", external_change_and_readonly_hold },
            { "unbound_and_zero_do_not_wake", unbound_and_zero_do_not_wake },
            { "second_press_after_hold_starts_fresh", second_press_after_hold_starts_fresh })
