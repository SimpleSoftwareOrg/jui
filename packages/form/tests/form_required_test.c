#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 256,
    slot_root = 0,
    slot_form = 1,
    slot_wrap = 2,
    slot_item = 3,
    slot_field = 4,
    slot_send = 5,
    slot_send_text = 6
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void start_page(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    sequence = 0;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = 0;
    component->type_name = records_writer_tail(&writer, type, (uint32_t)strlen(type));
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void add_form(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->surface = 0;
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply(&writer);
}

static void set_text(uint32_t slot, uint32_t key, const char *key_name, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    property->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void set_flag(uint32_t slot, uint32_t key, const char *key_name, uint32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_boolean;
    property->number = value;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    apply(&writer);
}

static void set_bound(uint32_t slot, uint32_t key, const char *key_name, const char *path) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void set_send_action(uint32_t slot) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"send", 4);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->value = records_value_program;
    property->flags |= records_property_event;
    property->key_name = records_writer_tail(&writer, "action", 6);
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void write_data(const char *path, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_string;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    write->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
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

static void click_slot(uint32_t slot) {
    uint32_t node = node_of(slot);
    if (node >= engine.frame.nodes) {
        return;
    }
    uint32_t left = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2;
    uint32_t top = sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2;
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *down = records_writer_start(&writer, records_kind_pointer, ++sequence);
    down->phase = records_pointer_down;
    down->pos_x = (int32_t)left * jui_pointer_unit;
    down->pos_y = (int32_t)top * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *release = records_writer_start(&writer, records_kind_pointer, ++sequence);
    release->phase = records_pointer_up;
    release->pos_x = (int32_t)left * jui_pointer_unit;
    release->pos_y = (int32_t)top * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
}

static uint32_t sent_actions(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < outbox.length;) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        count += header.kind == records_kind_action ? 1 : 0;
        offset += header.length;
    }
    return count;
}

static bool draws_text(const char *wanted, uint32_t below) {
    uint32_t length = (uint32_t)strlen(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes text = jui_engine_draw_text(&engine, draw);
        bool matches = draw->kind == jui_draw_text && text.length == length && memcmp(text.bytes, wanted, length) == 0;
        if (matches && sdk_top(draw->point) >= below) {
            return true;
        }
    }
    return false;
}

static bool is_invalid(uint32_t slot) {
    uint32_t node = node_of(slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return (engine.frame.a11y[i].flags & sdk_a11y_invalid) != 0;
        }
    }
    return false;
}

static void add_send_button(void) {
    uint32_t label = slot_send_text;
    add_basic(slot_send, "send", "Button");
    set_text(slot_send, 0, "variant", "primary");
    set_send_action(slot_send);
    add_basic(slot_send_text, "send_t", "Text");
    set_text(slot_send_text, 0, "text", "Send");
    set_children(slot_send, &label, 1);
}

static void build_nested_form(void) {
    uint32_t root_kids[] = {slot_form};
    uint32_t form_kids[] = {slot_wrap, slot_send};
    uint32_t wrap_kids[] = {slot_item};
    uint32_t item_kids[] = {slot_field};
    start_page(360, 480);
    add_basic(slot_root, "root", "Column");
    add_form(slot_form, "form", 6);
    set_text(slot_form, 0, "layout", "vertical");
    add_basic(slot_wrap, "wrap", "Column");
    add_form(slot_item, "item", 7);
    set_text(slot_item, 0, "label", "Nested");
    set_flag(slot_item, 1, "required", 1);
    add_basic(slot_field, "field", "TextField");
    set_text(slot_field, 0, "label", "Nested");
    set_bound(slot_field, 0, "value", "/nested");
    add_send_button();
    set_children(slot_root, root_kids, 1);
    set_children(slot_form, form_kids, 2);
    set_children(slot_wrap, wrap_kids, 1);
    set_children(slot_item, item_kids, 1);
    write_data("/nested", "");
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
}

static void nested_form_item_draws_required_message(ctest_t *test) {
    build_nested_form();
    click_slot(slot_send);
    uint32_t field = node_of(slot_field);
    uint32_t item = node_of(slot_item);
    uint32_t below = sdk_top(engine.frame.point[field]) + sdk_height(engine.frame.size[field]);
    CHECK_EQ_U64(test, sent_actions(), 0);
    CHECK(test, is_invalid(slot_field));
    CHECK(test, sdk_height(engine.frame.size[item]) > sdk_height(engine.frame.size[field]));
    CHECK(test, draws_text("This field is required", below));
}

static void standalone_form_item_draws_agent_error(ctest_t *test) {
    uint32_t root_kids[] = {slot_item};
    uint32_t item_kids[] = {slot_field};
    start_page(360, 480);
    add_basic(slot_root, "root", "Column");
    add_form(slot_item, "item", 7);
    set_text(slot_item, 0, "label", "Name");
    set_bound(slot_item, 3, "error", "/err");
    add_basic(slot_field, "field", "TextField");
    set_text(slot_field, 0, "label", "Name");
    set_bound(slot_field, 0, "value", "/name");
    set_children(slot_root, root_kids, 1);
    set_children(slot_item, item_kids, 1);
    write_data("/name", "Ana");
    write_data("/err", "Bad value");
    jui_engine_frame(&engine);
    uint32_t field = node_of(slot_field);
    uint32_t item = node_of(slot_item);
    uint32_t below = sdk_top(engine.frame.point[field]) + sdk_height(engine.frame.size[field]);
    CHECK(test, is_invalid(slot_field));
    CHECK(test, sdk_height(engine.frame.size[item]) > sdk_height(engine.frame.size[field]));
    CHECK(test, draws_text("Bad value", below));
}

static void range_form(bool bind_end) {
    uint32_t root_kids[] = {slot_form};
    uint32_t form_kids[] = {slot_item, slot_send};
    uint32_t item_kids[] = {slot_field};
    start_page(360, 480);
    add_basic(slot_root, "root", "Column");
    add_form(slot_form, "form", 6);
    set_text(slot_form, 0, "layout", "vertical");
    add_form(slot_item, "item", 7);
    set_text(slot_item, 0, "label", "Stay");
    set_flag(slot_item, 1, "required", 1);
    add_form(slot_field, "field", 3);
    set_bound(slot_field, 1, "start", "/from");
    if (bind_end) {
        set_bound(slot_field, 2, "end", "/to");
    }
    add_send_button();
    set_children(slot_root, root_kids, 1);
    set_children(slot_form, form_kids, 2);
    set_children(slot_item, item_kids, 1);
    write_data("/from", "");
    write_data("/to", "2027-01-02");
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
}

static void required_date_range_checks_start_and_end(ctest_t *test) {
    range_form(true);
    click_slot(slot_send);
    CHECK_EQ_U64(test, sent_actions(), 0);
    CHECK(test, is_invalid(slot_field));
    CHECK(test, draws_text("This field is required", 0));
    write_data("/from", "2027-01-01");
    jui_engine_frame(&engine);
    click_slot(slot_send);
    CHECK_EQ_U64(test, sent_actions(), 1);
    range_form(false);
    click_slot(slot_send);
    CHECK_EQ_U64(test, sent_actions(), 1);
}

CTEST_SUITE("form_required",
            {"nested_form_item_draws_required_message", nested_form_item_draws_required_message},
            {"standalone_form_item_draws_agent_error", standalone_form_item_draws_agent_error},
            {"required_date_range_checks_start_and_end", required_date_range_checks_start_and_end})
