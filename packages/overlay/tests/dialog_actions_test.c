#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "records/records.h"
#include "records/program.h"

enum {
    test_overlay_slot = 1,
    test_dialog_kind = 0,
    test_sheet_kind = 1,
    test_dialog_title_slot = 0,
    test_dialog_open_slot = 1,
    test_surface = 0,
    test_buffer_bytes = 4096,
    test_program_bytes = 128,
    test_root_slot = 0,
    test_dialog_slot = 1,
    test_second_dialog_slot = 2,
    test_body_slot = 10,
    test_more_slot = 11,
    test_third_slot = 12,
    test_next_slot = 13,
    test_first_button = 20,
    test_second_button = 21,
    test_label_first = 30,
    test_label_second = 31,
    test_label_body = 32,
    test_label_more = 33,
    test_label_third = 34,
    test_label_next = 35,
    test_body_text = 40,
    test_more_text = 41,
    test_hidden_slot = 50,
    test_pending_slot = 51,
    test_key_tab = records_key_named_base + records_named_tab,
    test_event_step = 16000,
    test_wide = 1280,
    test_phone = 390,
    test_tall = 640
};

static const char test_overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[test_buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static bool root_written;

static uint32_t text_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static RecordsSpan tail_text(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, text_length(text));
}

static uint32_t put_id(uint32_t slot, char *out) {
    if (slot == 0) {
        memcpy(out, "root", 4);
        return 4;
    }
    out[0] = 'n';
    out[1] = (char)('0' + slot / 10);
    out[2] = (char)('0' + slot % 10);
    return 3;
}

static void *begin_record(RecordsWriter *writer, uint32_t kind) {
    sequence++;
    records_writer_open(writer, buffer, test_buffer_bytes, sequence);
    return records_writer_start(writer, kind, 0);
}

static void apply_record(RecordsWriter *writer) {
    uint32_t used = records_writer_finish(writer);
    JuiBytes bytes = {buffer, used > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void set_preferences(uint32_t scale) {
    RecordsWriter writer;
    RecordsPreferences *prefs = begin_record(&writer, records_kind_preferences);
    prefs->scheme = records_scheme_light;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = scale;
    apply_record(&writer);
}

static void start_catalog(void) {
    RecordsWriter writer;
    RecordsCatalog *catalog = begin_record(&writer, records_kind_catalog);
    catalog->catalog = test_overlay_slot;
    catalog->catalog_hash = overlay_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, test_overlay_id, (uint32_t)sizeof test_overlay_id - 1);
    apply_record(&writer);
    (void)jui_engine_register(&engine, overlay_package());
}

static void start_page(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    sequence = 0;
    root_written = false;
    jui_engine_init(&engine);
    start_catalog();
    RecordsSurfaceCreate *surface = begin_record(&writer, records_kind_surface_create);
    surface->surface = test_surface;
    surface->catalog = 0;
    surface->surface_id = tail_text(&writer, "main");
    apply_record(&writer);
    RecordsViewport *viewport = begin_record(&writer, records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer);
    set_preferences(scale);
}

static void add_basic(uint32_t slot, const char *type) {
    char identifier[4];
    uint32_t length = put_id(slot, identifier);
    RecordsWriter writer;
    RecordsComponent *component = begin_record(&writer, records_kind_component);
    component->surface = test_surface;
    component->component = slot;
    component->catalog = 0;
    component->type = RECORDS_NONE;
    component->component_id = records_writer_tail(&writer, identifier, length);
    component->type_name = tail_text(&writer, type);
    apply_record(&writer);
}

static void add_overlay(uint32_t slot, uint32_t type) {
    char identifier[4];
    uint32_t length = put_id(slot, identifier);
    RecordsWriter writer;
    RecordsComponent *component = begin_record(&writer, records_kind_component);
    component->surface = test_surface;
    component->component = slot;
    component->catalog = test_overlay_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, identifier, length);
    apply_record(&writer);
}

static void set_property_text(uint32_t slot, uint32_t key, const char *key_name, const char *text) {
    RecordsWriter writer;
    RecordsProperty *property = begin_record(&writer, records_kind_property);
    property->surface = test_surface;
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    if (key_name != 0) {
        property->key_name = tail_text(&writer, key_name);
    }
    property->text = tail_text(&writer, text);
    apply_record(&writer);
}

static void set_property_flag(uint32_t slot, uint32_t key, bool flag) {
    RecordsWriter writer;
    RecordsProperty *property = begin_record(&writer, records_kind_property);
    property->surface = test_surface;
    property->component = slot;
    property->key = key;
    property->value = records_value_boolean;
    property->number = flag ? 1 : 0;
    apply_record(&writer);
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    RecordsChildren *children = begin_record(&writer, records_kind_children);
    children->surface = test_surface;
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply_record(&writer);
}

static void set_action(uint32_t slot, const char *name) {
    uint8_t program[test_program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)name, text_length(name));
    records_program_emit(&program_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsProperty *property = begin_record(&writer, records_kind_property);
    property->surface = test_surface;
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_program;
    property->flags = records_property_event;
    property->key_name = tail_text(&writer, "action");
    property->text = records_writer_tail(&writer, program, length);
    apply_record(&writer);
}

static void add_text(uint32_t slot, const char *text) {
    add_basic(slot, "Text");
    set_property_text(slot, RECORDS_NONE, "text", text);
}

static void add_button(uint32_t slot, uint32_t label, const char *text, const char *action) {
    add_basic(slot, "Button");
    set_action(slot, action);
    add_text(label, text);
    set_children(slot, &label, 1);
}

static void add_column(uint32_t slot, const uint32_t *kids, uint32_t count) {
    add_basic(slot, "Column");
    set_children(slot, kids, count);
}

static void attach_root(uint32_t slot) {
    if (!root_written) {
        add_basic(test_root_slot, "Column");
        set_children(test_root_slot, &slot, 1);
        root_written = true;
    }
}

static void add_dialog(uint32_t slot, const char *title, const uint32_t *kids, uint32_t count) {
    attach_root(slot);
    add_overlay(slot, test_dialog_kind);
    set_property_text(slot, test_dialog_title_slot, 0, title);
    set_property_flag(slot, test_dialog_open_slot, true);
    set_children(slot, kids, count);
}

static void add_sheet(uint32_t slot, const char *title, const uint32_t *kids, uint32_t count) {
    attach_root(slot);
    add_overlay(slot, test_sheet_kind);
    set_property_text(slot, test_dialog_title_slot, 0, title);
    set_property_flag(slot, test_dialog_open_slot, true);
    set_children(slot, kids, count);
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

static SdkPoint point_of(uint32_t slot) {
    return engine.frame.point[node_of(slot)];
}

static SdkSize size_of(uint32_t slot) {
    return engine.frame.size[node_of(slot)];
}

static uint32_t right_of(uint32_t slot) {
    return sdk_left(point_of(slot)) + sdk_width(size_of(slot));
}

static uint32_t bottom_of(uint32_t slot) {
    return sdk_top(point_of(slot)) + sdk_height(size_of(slot));
}

static void send_key(uint32_t code) {
    RecordsWriter writer;
    RecordsKey *key = begin_record(&writer, records_kind_key);
    key->phase = records_key_down;
    key->code = code;
    apply_record(&writer);
    jui_engine_frame(&engine);
}

static void send_scroll(uint32_t left, uint32_t top, int32_t delta) {
    RecordsWriter writer;
    RecordsPointer *pointer = begin_record(&writer, records_kind_pointer);
    pointer->phase = records_pointer_scroll;
    pointer->pos_x = (int32_t)left * jui_pointer_unit;
    pointer->pos_y = (int32_t)top * jui_pointer_unit;
    pointer->delta_y = (int32_t)delta * jui_pointer_unit;
    pointer->time = (uint64_t)sequence * test_event_step;
    apply_record(&writer);
    jui_engine_frame(&engine);
}

static uint32_t focused_slot(uint32_t *slots, uint32_t count) {
    uint32_t row = engine.focus.row;
    for (uint32_t i = 0; i < count; i++) {
        if (jui_component_row(&engine.tables, slots[i]) == row) {
            return slots[i];
        }
    }
    return jui_row_none;
}

static void two_bodies_before_buttons_share_one_line(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_more_text, test_first_button, test_second_button};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 4);
    add_text(test_body_text, "Line");
    add_text(test_more_text, "A line of words that takes the whole width of the dialog so the old row cannot hold it.");
    add_button(test_first_button, test_label_first, "Keep open", "keep");
    add_button(test_second_button, test_label_second, "Close anyway", "close");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_top(point_of(test_first_button)), sdk_top(point_of(test_second_button)));
    CHECK(test, sdk_left(point_of(test_first_button)) < sdk_left(point_of(test_second_button)));
    CHECK(test, sdk_top(point_of(test_body_text)) < sdk_top(point_of(test_more_text)));
    CHECK(test, bottom_of(test_more_text) <= sdk_top(point_of(test_first_button)));
}

static void only_buttons_are_actions_without_body(ctest_t *test) {
    uint32_t kids[] = {test_first_button, test_second_button};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "", kids, 2);
    add_button(test_first_button, test_label_first, "Keep open", "keep");
    add_button(test_second_button, test_label_second, "Close anyway", "close");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_top(point_of(test_first_button)), sdk_top(point_of(test_second_button)));
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t gap = sdk_token(sdk_token_gap);
    JuiRect card = engine.frame.overlays[0].box;
    CHECK_EQ_U64(test, sdk_height(card.size), padding * 2 + gap * 2 + sdk_height(size_of(test_first_button)));
}

static void first_button_before_text_belongs_to_body(ctest_t *test) {
    uint32_t kids[] = {test_first_button, test_body_text, test_second_button};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 3);
    add_button(test_first_button, test_label_first, "Body", "body");
    add_text(test_body_text, "Words");
    add_button(test_second_button, test_label_second, "Action", "action");
    jui_engine_frame(&engine);
    CHECK(test, sdk_top(point_of(test_first_button)) < sdk_top(point_of(test_body_text)));
    CHECK(test, sdk_top(point_of(test_body_text)) < sdk_top(point_of(test_second_button)));
    CHECK(test, sdk_left(point_of(test_second_button)) > sdk_left(point_of(test_first_button)));
}

static void without_any_button_every_child_is_body(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_more_text, test_third_slot};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Words", kids, 3);
    add_text(test_body_text, "One");
    add_text(test_more_text, "Two");
    add_text(test_third_slot, "Three");
    jui_engine_frame(&engine);
    CHECK(test, sdk_top(point_of(test_body_text)) < sdk_top(point_of(test_more_text)));
    CHECK(test, sdk_top(point_of(test_more_text)) < sdk_top(point_of(test_third_slot)));
    CHECK_EQ_U64(test, sdk_left(point_of(test_body_text)), sdk_left(point_of(test_more_text)));
    CHECK_EQ_U64(test, sdk_left(point_of(test_more_text)), sdk_left(point_of(test_third_slot)));
}

static void hidden_child_at_end_does_not_cut_actions(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_first_button, test_second_button, test_hidden_slot};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 4);
    add_text(test_body_text, "Line");
    add_button(test_first_button, test_label_first, "Keep open", "keep");
    add_button(test_second_button, test_label_second, "Close anyway", "close");
    add_sheet(test_hidden_slot, "", 0, 0);
    set_property_flag(test_hidden_slot, test_dialog_open_slot, false);
    jui_engine_frame(&engine);
    uint32_t padding = sdk_token(sdk_token_card_padding);
    JuiRect card = engine.frame.overlays[0].box;
    CHECK_EQ_U64(test, sdk_top(point_of(test_first_button)), sdk_top(point_of(test_second_button)));
    CHECK_EQ_U64(test, right_of(test_second_button), sdk_left(card.point) + sdk_width(card.size) - padding);
}

static void pending_child_at_end_does_not_cut_actions(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_first_button, test_second_button, test_pending_slot};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 4);
    add_text(test_body_text, "Line");
    add_button(test_first_button, test_label_first, "Keep open", "keep");
    add_button(test_second_button, test_label_second, "Close anyway", "close");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_top(point_of(test_first_button)), sdk_top(point_of(test_second_button)));
}

static void narrow_large_text_stacks_long_buttons(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_first_button, test_second_button};
    start_page(test_phone - 70, test_tall, 200);
    add_dialog(test_dialog_slot, "Pay", kids, 3);
    add_text(test_body_text, "Choose one");
    add_button(test_first_button, test_label_first, "Keep this order open for the guest", "keep");
    add_button(test_second_button, test_label_second, "Close the order and print the bill", "close");
    jui_engine_frame(&engine);
    CHECK(test, sdk_top(point_of(test_first_button)) < sdk_top(point_of(test_second_button)));
    CHECK(test, sdk_left(point_of(test_first_button)) >= 0);
    CHECK(test, right_of(test_first_button) <= test_phone - 70);
    CHECK(test, right_of(test_second_button) <= test_phone - 70);
    CHECK_EQ_U64(test, right_of(test_first_button), right_of(test_second_button));
}

static void tab_order_follows_children_before_and_after(ctest_t *test) {
    uint32_t kids[] = {test_first_button, test_body_text, test_second_button, test_third_slot};
    uint32_t focusable[] = {test_first_button, test_second_button, test_third_slot};
    start_page(test_wide, test_tall, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 4);
    add_button(test_first_button, test_label_first, "Body", "body");
    add_text(test_body_text, "Words");
    add_button(test_second_button, test_label_second, "One", "one");
    add_button(test_third_slot, test_label_third, "Two", "two");
    jui_engine_frame(&engine);
    send_key(test_key_tab);
    CHECK_EQ_U64(test, focused_slot(focusable, 3), test_first_button);
    send_key(test_key_tab);
    CHECK_EQ_U64(test, focused_slot(focusable, 3), test_second_button);
    send_key(test_key_tab);
    CHECK_EQ_U64(test, focused_slot(focusable, 3), test_third_slot);
}

static void add_long_body(uint32_t *body_kids) {
    for (uint32_t i = 0; i < 12; i++) {
        body_kids[i] = test_label_body + i;
        add_text(body_kids[i], "A long line of the body that has to scroll");
    }
}

static bool buttons_inside_window(void) {
    bool first = sdk_top(point_of(test_first_button)) >= 0 && bottom_of(test_first_button) <= 300;
    bool second = sdk_top(point_of(test_second_button)) >= 0 && bottom_of(test_second_button) <= 300;
    return first && second;
}

static void low_window_scrolls_body_and_keeps_buttons(ctest_t *test) {
    uint32_t body_kids[12];
    uint32_t kids[] = {test_body_slot, test_first_button, test_second_button};
    start_page(test_phone, 300, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 3);
    add_long_body(body_kids);
    add_column(test_body_slot, body_kids, 12);
    add_button(test_first_button, test_label_first, "Keep", "keep");
    add_button(test_second_button, test_label_second, "Close", "close");
    jui_engine_frame(&engine);
    uint32_t body = node_of(test_body_slot);
    const JuiScroll *before = jui_frame_scroll_of(&engine.frame, body);
    CHECK(test, before != 0 && jui_scroll_limit(before) > 0);
    CHECK(test, buttons_inside_window());
    uint32_t middle = sdk_left(engine.frame.point[body]) + sdk_width(engine.frame.size[body]) / 2;
    send_scroll(middle, 120, 120);
    const JuiScroll *after = jui_frame_scroll_of(&engine.frame, body);
    CHECK(test, after != 0 && after->offset > 0);
    CHECK(test, buttons_inside_window());
}

static void long_first_part_gives_way_to_the_parts_below(ctest_t *test) {
    uint32_t body_kids[12];
    uint32_t kids[] = {test_body_slot, test_more_text, test_first_button, test_second_button};
    start_page(test_phone, 300, 100);
    add_dialog(test_dialog_slot, "Pay", kids, 4);
    add_long_body(body_kids);
    add_column(test_body_slot, body_kids, 12);
    add_text(test_more_text, "Change");
    add_button(test_first_button, test_label_first, "Keep", "keep");
    add_button(test_second_button, test_label_second, "Close", "close");
    jui_engine_frame(&engine);
    const JuiScroll *body = jui_frame_scroll_of(&engine.frame, node_of(test_body_slot));
    CHECK(test, body != 0 && jui_scroll_limit(body) > 0);
    uint32_t seen_to = body == 0 ? 0 : sdk_top(body->rect.point) + sdk_height(body->rect.size);
    CHECK_EQ_U64(test, seen_to + sdk_token(sdk_token_gap), sdk_top(point_of(test_more_text)));
    CHECK(test, bottom_of(test_more_text) <= sdk_top(point_of(test_first_button)));
    CHECK(test, buttons_inside_window());
}

static void sheet_actions_follow_the_same_rule(ctest_t *test) {
    uint32_t kids[] = {test_body_text, test_more_text, test_first_button, test_second_button};
    start_page(test_wide, test_tall, 100);
    add_sheet(test_dialog_slot, "Pay", kids, 4);
    add_text(test_body_text, "Line");
    add_text(test_more_text, "A line of words that takes the whole width of the sheet so the old row cannot hold it.");
    add_button(test_first_button, test_label_first, "Keep open", "keep");
    add_button(test_second_button, test_label_second, "Close anyway", "close");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_top(point_of(test_first_button)), sdk_top(point_of(test_second_button)));
    CHECK(test, sdk_left(point_of(test_first_button)) < sdk_left(point_of(test_second_button)));
    CHECK(test, sdk_top(point_of(test_body_text)) < sdk_top(point_of(test_more_text)));
}

static void sheet_of_buttons_alone_is_a_list(ctest_t *test) {
    uint32_t kids[] = {test_first_button, test_second_button};
    start_page(test_wide, test_tall, 100);
    add_sheet(test_dialog_slot, "Order", kids, 2);
    add_button(test_first_button, test_label_first, "Pay", "keep");
    add_button(test_second_button, test_label_second, "Split the bill", "close");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_left(point_of(test_first_button)), sdk_left(point_of(test_second_button)));
    CHECK_EQ_U64(test, sdk_width(size_of(test_first_button)), sdk_width(size_of(test_second_button)));
    CHECK_EQ_U64(test, bottom_of(test_first_button) + sdk_token(sdk_token_gap), sdk_top(point_of(test_second_button)));
}

CTEST_SUITE("dialog_actions",
            { "two_bodies_before_buttons_share_one_line", two_bodies_before_buttons_share_one_line },
            { "only_buttons_are_actions_without_body", only_buttons_are_actions_without_body },
            { "first_button_before_text_belongs_to_body", first_button_before_text_belongs_to_body },
            { "without_any_button_every_child_is_body", without_any_button_every_child_is_body },
            { "hidden_child_at_end_does_not_cut_actions", hidden_child_at_end_does_not_cut_actions },
            { "pending_child_at_end_does_not_cut_actions", pending_child_at_end_does_not_cut_actions },
            { "narrow_large_text_stacks_long_buttons", narrow_large_text_stacks_long_buttons },
            { "tab_order_follows_children_before_and_after", tab_order_follows_children_before_and_after },
            { "low_window_scrolls_body_and_keeps_buttons", low_window_scrolls_body_and_keeps_buttons },
            { "long_first_part_gives_way_to_the_parts_below", long_first_part_gives_way_to_the_parts_below },
            { "sheet_actions_follow_the_same_rule", sheet_actions_follow_the_same_rule },
            { "sheet_of_buttons_alone_is_a_list", sheet_of_buttons_alone_is_a_list })
