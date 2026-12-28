#include "ctest/ctest.h"
#include "packages/pos/pos.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    pos_keypad = 0,
    pos_cart_line = 3,
    pos_keypad_value = 0,
    pos_keypad_max = 2,
    pos_keypad_label = 4,
    pos_keypad_currency = 5,
    pos_keypad_locale = 6,
    pos_cart_line_label = 0,
    pos_cart_line_quantity = 1,
    pos_cart_line_price = 2,
    pos_cart_line_min = 4
};

enum {
    basic_slot = 0,
    pos_slot = 1,
    slot_root = 0,
    slot_first = 1,
    slot_second = 2,
    view_width = 420,
    view_tall = 420,
    view_two = 700,
    view_short = 200,
    buffer_bytes = 512,
    key_seven = 0,
    key_nine = 2,
    key_five = 4,
    key_double_zero = pos_key_double_zero,
    key_delete = pos_key_delete,
    key_ok = pos_key_ok,
    keypad_buttons = pos_keypad_keys_total + 1,
    code_tab = records_key_named_base + records_named_tab,
    code_backspace = records_key_named_base + records_named_backspace,
    line_minus = 0,
    line_plus = 1,
    line_buttons = 2,
    drag_distance = 60,
    tap_step_us = 20000
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char pos_id[] = "io.github.simplesoftwareorg.jui.pos.v1";

static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program_bytes[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t refused;
static uint64_t clock_us;

static RecordsSpan span_of(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void end_record(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    refused += jui_engine_apply(&engine, bytes) != jui_apply_ok ? 1 : 0;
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

static void set_viewport(uint32_t width, uint32_t height) {
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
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

static void set_number(uint32_t slot, uint32_t key, double number) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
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

static void put_data_number(const char *path, double number) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_number;
    record->path = span_of(path);
    record->number = number;
    end_record();
}

static void send_pointer(uint32_t phase, SdkPoint point, uint32_t buttons) {
    clock_us += tap_step_us;
    RecordsPointer *record = open_record(records_kind_pointer);
    record->phase = phase;
    record->pos_x = (int32_t)sdk_left(point) * jui_pointer_unit;
    record->pos_y = (int32_t)sdk_top(point) * jui_pointer_unit;
    record->time = clock_us;
    record->buttons = buttons;
    end_record();
}

static void setup_base(uint32_t height) {
    jui_engine_init(&engine);
    sequence = 0;
    refused = 0;
    clock_us = 1000000;
    put_catalog(basic_slot, basic_id, 0);
    put_catalog(pos_slot, pos_id, pos_package()->catalog_hash);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = basic_slot;
    surface->surface_id = span_of("main");
    end_record();
    set_viewport(view_width, height);
    (void)jui_engine_register(&engine, pos_package());
}

static void setup_keypad(uint32_t height) {
    uint32_t kids[] = {slot_first};
    setup_base(height);
    add_basic(slot_root, "root", "List");
    add_pos(slot_first, "pad", pos_keypad);
    set_children(slot_root, kids, 1);
    set_bound(slot_first, pos_keypad_value, "/tendered");
    set_number(slot_first, pos_keypad_max, 99999);
    set_text(slot_first, pos_keypad_label, "Amount");
    put_data_number("/tendered", 0);
    jui_engine_frame(&engine);
}

static void setup_cart_line(uint32_t height) {
    uint32_t kids[] = {slot_first, slot_second};
    setup_base(height);
    add_basic(slot_root, "root", "List");
    add_pos(slot_first, "line", pos_cart_line);
    add_pos(slot_second, "pad", pos_keypad);
    set_children(slot_root, kids, 2);
    set_text(slot_first, pos_cart_line_label, "Beer");
    set_text(slot_first, pos_cart_line_price, "4.50");
    set_bound(slot_first, pos_cart_line_quantity, "/qty");
    set_number(slot_first, pos_cart_line_min, 0);
    set_bound(slot_second, pos_keypad_value, "/tendered");
    set_text(slot_second, pos_keypad_label, "Amount");
    put_data_number("/qty", 2);
    put_data_number("/tendered", 0);
    jui_engine_frame(&engine);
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

static uint32_t collect_buttons(uint32_t node, const JuiDraw **out, uint32_t cap) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && is_button_box(draw->style) && count < cap) {
            out[count++] = draw;
        }
    }
    return count;
}

static SdkPoint center_of(const JuiDraw *draw) {
    return sdk_point(sdk_left(draw->point) + sdk_width(draw->size) / 2, sdk_top(draw->point) + sdk_height(draw->size) / 2);
}

static uint32_t pressed_mask(uint32_t node, uint32_t expected_count) {
    const JuiDraw *buttons[keypad_buttons];
    uint32_t count = collect_buttons(node, buttons, keypad_buttons);
    uint32_t mask = 0;
    if (count != expected_count) {
        return UINT32_MAX;
    }
    for (uint32_t i = 0; i < count; i++) {
        if ((buttons[i]->style & (uint32_t)sdk_variant_pressed << sdk_variant_shift) != 0) {
            mask |= 1U << i;
        }
    }
    return mask;
}

static uint32_t hovered_mask(uint32_t node, uint32_t expected_count) {
    const JuiDraw *buttons[keypad_buttons];
    uint32_t count = collect_buttons(node, buttons, keypad_buttons);
    uint32_t mask = 0;
    if (count != expected_count) {
        return UINT32_MAX;
    }
    for (uint32_t i = 0; i < count; i++) {
        if ((buttons[i]->style & (uint32_t)sdk_variant_hover << sdk_variant_shift) != 0) {
            mask |= 1U << i;
        }
    }
    return mask;
}

static SdkPoint button_center(uint32_t node, uint32_t index, uint32_t expected_count) {
    const JuiDraw *buttons[keypad_buttons];
    uint32_t count = collect_buttons(node, buttons, keypad_buttons);
    return count == expected_count && index < count ? center_of(buttons[index]) : 0;
}

static void check_finger_press(ctest_t *test, uint32_t slot, uint32_t target, uint32_t count) {
    uint32_t node = node_for(slot);
    SdkPoint spot = button_center(node, target, count);
    CHECK_EQ_U64(test, refused, 0);
    CHECK_EQ_U64(test, pressed_mask(node, count), 0);
    send_pointer(records_pointer_down, spot, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot), count), 1U << target);
    send_pointer(records_pointer_up, spot, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot), count), 0);
}

static void keypad_finger_presses_only_the_touched_key(ctest_t *test) {
    setup_keypad(view_tall);
    check_finger_press(test, slot_first, key_seven, keypad_buttons);
    check_finger_press(test, slot_first, key_delete, keypad_buttons);
    check_finger_press(test, slot_first, key_ok, keypad_buttons);
}

static void cart_line_finger_presses_only_the_touched_stepper(ctest_t *test) {
    setup_cart_line(view_tall);
    check_finger_press(test, slot_first, line_minus, line_buttons);
    check_finger_press(test, slot_first, line_plus, line_buttons);
}

static void check_scroll_cancels_press(ctest_t *test, uint32_t target, uint32_t count) {
    uint32_t node = node_for(slot_first);
    SdkPoint start = button_center(node, target, count);
    uint32_t moved_top = sdk_top(start) > drag_distance ? sdk_top(start) - drag_distance : 0;
    SdkPoint moved = sdk_point(sdk_left(start), moved_top);
    send_pointer(records_pointer_down, start, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 1U << target);
    send_pointer(records_pointer_move, moved, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 0);
    CHECK(test, engine.frame.scroll_count > 0 && engine.frame.scrolls[0].offset > 0);
    send_pointer(records_pointer_up, moved, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 0);
}

static void scrolling_away_clears_the_keypad_pressed_look(ctest_t *test) {
    setup_keypad(view_short);
    check_scroll_cancels_press(test, key_seven, keypad_buttons);
}

static void scrolling_away_clears_the_cart_line_pressed_look(ctest_t *test) {
    setup_cart_line(view_short);
    check_scroll_cancels_press(test, line_plus, line_buttons);
}

static void check_mouse_hold_keeps_pressed_key(ctest_t *test, uint32_t from, uint32_t other, uint32_t count) {
    uint32_t node = node_for(slot_first);
    SdkPoint start = button_center(node, from, count);
    SdkPoint across = button_center(node, other, count);
    send_pointer(records_pointer_move, start, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, hovered_mask(node_for(slot_first), count), 1U << from);
    send_pointer(records_pointer_down, start, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 1U << from);
    CHECK_EQ_U64(test, hovered_mask(node_for(slot_first), count), 1U << from);
    send_pointer(records_pointer_move, across, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 1U << from);
    CHECK_EQ_U64(test, hovered_mask(node_for(slot_first), count), 0);
    send_pointer(records_pointer_up, across, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot_first), count), 0);
}

static void mouse_keeps_the_pressed_look_until_release(ctest_t *test) {
    setup_keypad(view_tall);
    check_mouse_hold_keeps_pressed_key(test, key_seven, key_nine, keypad_buttons);
    setup_cart_line(view_tall);
    check_mouse_hold_keeps_pressed_key(test, line_plus, line_minus, line_buttons);
}

static void send_key(uint32_t code) {
    clock_us += tap_step_us;
    RecordsKey *record = open_record(records_kind_key);
    record->time = clock_us;
    record->phase = records_key_down;
    record->code = code;
    end_record();
}

static void send_text(const char *text) {
    clock_us += tap_step_us;
    RecordsText *record = open_record(records_kind_text);
    record->time = clock_us;
    record->phase = records_text_commit;
    record->text = span_of(text);
    end_record();
}

static uint32_t find_data(const char *path) {
    uint32_t root = jui_data_root(&engine.data, 0);
    return jui_data_find_raw(&engine.data, root, (const uint8_t *)path, (uint32_t)strlen(path));
}

static double data_number(const char *path) {
    uint32_t node = find_data(path);
    return node != jui_data_none ? jui_number_to_double(jui_data_number(&engine.data, node)) : -1;
}

static void tap_key(ctest_t *test, uint32_t slot, uint32_t target) {
    SdkPoint spot = button_center(node_for(slot), target, keypad_buttons);
    send_pointer(records_pointer_down, spot, records_button_touch);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, pressed_mask(node_for(slot), keypad_buttons), 1U << target);
    send_pointer(records_pointer_up, spot, records_button_touch);
    jui_engine_frame(&engine);
}

static void setup_keypad_custom(uint32_t max, const char *currency, bool with_data, double initial) {
    uint32_t kids[] = {slot_first};
    setup_base(view_tall);
    add_basic(slot_root, "root", "List");
    add_pos(slot_first, "pad", pos_keypad);
    set_children(slot_root, kids, 1);
    set_bound(slot_first, pos_keypad_value, "/v");
    set_number(slot_first, pos_keypad_max, (double)max);
    set_text(slot_first, pos_keypad_label, "Amount");
    if (currency != 0) {
        set_text(slot_first, pos_keypad_currency, currency);
        set_text(slot_first, pos_keypad_locale, "en-GB");
    }
    if (with_data) {
        put_data_number("/v", initial);
    }
    jui_engine_frame(&engine);
}

static void keypad_currency_keeps_redo_and_undo(ctest_t *test) {
    setup_keypad_custom(9999, "EUR", true, 12);
    tap_key(test, slot_first, key_nine);
    tap_key(test, slot_first, key_nine);
    tap_key(test, slot_first, key_nine);
    CHECK(test, data_number("/v") == 1299);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, data_number("/v") == 129);
    put_data_number("/v", 0);
    jui_engine_frame(&engine);
    tap_key(test, slot_first, key_five);
    CHECK(test, jui_frame_undo(&engine, 0));
    tap_key(test, slot_first, key_delete);
    tap_key(test, slot_first, key_double_zero);
    CHECK(test, jui_frame_redo(&engine, 0));
    CHECK(test, data_number("/v") == 5);
}

static void keypad_absent_and_fraction(ctest_t *test) {
    setup_keypad_custom(99, 0, false, 0);
    CHECK_EQ_U64(test, find_data("/v"), jui_data_none);
    send_key(code_tab);
    send_text("0");
    jui_engine_frame(&engine);
    CHECK(test, find_data("/v") != jui_data_none && data_number("/v") == 0);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK_EQ_U64(test, find_data("/v"), jui_data_none);
    put_data_number("/v", 12.5);
    jui_engine_frame(&engine);
    send_text("9");
    jui_engine_frame(&engine);
    CHECK(test, data_number("/v") == 12.5);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, 0), 0);
}

static void add_keypad(uint32_t slot, const char *name, const char *path) {
    add_pos(slot, name, pos_keypad);
    set_bound(slot, pos_keypad_value, path);
    set_number(slot, pos_keypad_max, 9999);
    put_data_number(path, 0);
}

static void check_pair(ctest_t *test, double first, double second) {
    CHECK(test, data_number("/a") == first);
    CHECK(test, data_number("/b") == second);
}

static void two_keypads_keep_separate_steps(ctest_t *test) {
    uint32_t kids[] = {slot_first, slot_second};
    setup_base(view_two);
    add_basic(slot_root, "root", "Column");
    add_keypad(slot_first, "a", "/a");
    add_keypad(slot_second, "b", "/b");
    set_children(slot_root, kids, 2);
    jui_engine_frame(&engine);
    send_key(code_tab); send_text("5");
    send_key(code_tab); send_text("7");
    jui_engine_frame(&engine);
    check_pair(test, 5, 7);
    CHECK(test, jui_frame_undo(&engine, 0));
    check_pair(test, 5, 0);
    send_key(code_backspace);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_redo(&engine, 0));
    check_pair(test, 5, 7);
    CHECK(test, jui_frame_undo(&engine, 0));
    CHECK(test, jui_frame_undo(&engine, 0));
    check_pair(test, 0, 0);
}

CTEST_SUITE("pos_press",
            { "keypad_finger_presses_only_the_touched_key", keypad_finger_presses_only_the_touched_key },
            { "cart_line_finger_presses_only_the_touched_stepper", cart_line_finger_presses_only_the_touched_stepper },
            { "scrolling_away_clears_the_keypad_pressed_look", scrolling_away_clears_the_keypad_pressed_look },
            { "scrolling_away_clears_the_cart_line_pressed_look", scrolling_away_clears_the_cart_line_pressed_look },
            { "mouse_keeps_the_pressed_look_until_release", mouse_keeps_the_pressed_look_until_release },
            { "keypad_currency_keeps_redo_and_undo", keypad_currency_keeps_redo_and_undo },
            { "keypad_absent_and_fraction", keypad_absent_and_fraction },
            { "two_keypads_keep_separate_steps", two_keypads_keep_separate_steps })
