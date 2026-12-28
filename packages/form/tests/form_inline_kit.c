#include "form_inline_kit.h"

#include "packages/form/form.h"
#include "records/records.h"

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;

JuiEngine *inline_engine(void) {
    return &engine;
}

static uint32_t text_span(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static RecordsSpan tail_str(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, text_span(text));
}

static void open_writer(RecordsWriter *writer) {
    sequence++;
    records_writer_open(writer, buffer, buffer_bytes, sequence);
}

static void apply(RecordsWriter *writer) {
    uint32_t used = records_writer_finish(writer) > 0 ? writer->used : 0;
    JuiBytes bytes = {buffer, used};
    (void)jui_engine_apply(&engine, bytes);
}

static void set_prefs(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
    open_writer(&writer);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->scheme = records_scheme_light;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = scale & UINT16_MAX;
    apply(&writer);
}

void inline_start_page(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    sequence = 0;
    jui_engine_init(&engine);
    open_writer(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = tail_str(&writer, form_id);
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
    open_writer(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    set_prefs(width, height, scale);
}

void inline_add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = 0;
    component->type_name = tail_str(&writer, type);
    component->component_id = tail_str(&writer, name);
    apply(&writer);
}

void inline_add_form(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = tail_str(&writer, name);
    apply(&writer);
}

void inline_set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->surface = 0;
    children->component = slot;
    children->template = RECORDS_NONE;
    uint32_t byte_count = count * 4u;
    children->list = records_writer_tail(&writer, kids, byte_count);
    apply(&writer);
}

void inline_set_text(uint32_t slot, uint32_t key, const char *key_name, const char *value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    property->key_name = tail_str(&writer, key_name);
    property->text = tail_str(&writer, value);
    apply(&writer);
}

void inline_set_number(uint32_t slot, uint32_t key, double value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_number;
    property->number = value;
    apply(&writer);
}

void inline_set_weight(uint32_t slot, double value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = sdk_slot_weight;
    property->key_name = tail_str(&writer, "weight");
    property->value = records_value_number;
    property->number = value;
    apply(&writer);
}

void inline_set_bound(uint32_t slot, uint32_t key, const char *key_name, const char *path) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, text_span(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    open_writer(&writer);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->key_name = tail_str(&writer, key_name);
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

void inline_write_data(const char *path, const char *value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_string;
    write->path = tail_str(&writer, path);
    write->text = tail_str(&writer, value);
    apply(&writer);
}

void inline_write_empty_array(const char *path) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_array;
    write->path = tail_str(&writer, path);
    apply(&writer);
}

uint32_t inline_row_of(uint32_t slot) {
    return jui_component_row(&engine.tables, slot);
}

uint32_t inline_node_of(uint32_t slot) {
    uint32_t row = inline_row_of(slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

void inline_send_key(uint32_t named) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + named;
    apply(&writer);
    jui_engine_frame(&engine);
}

void inline_add_labeled_field(uint32_t index, const char *label, const char *path, const char *error) {
    static const char *const item_names[] = {"item0", "item1", "item2", "item3", "item4"};
    static const char *const field_names[] = {"field0", "field1", "field2", "field3", "field4"};
    uint32_t item = slot_item_base + index;
    uint32_t field = slot_field_base + index;
    inline_add_form(item, item_names[index], item_kind);
    if (label != 0) {
        inline_set_text(item, 0, "label", label);
    }
    if (error != 0) {
        inline_set_text(item, 3, "error", error);
    }
    inline_add_basic(field, field_names[index], "TextField");
    inline_set_bound(field, 0, "value", path);
    inline_set_children(item, &field, 1);
    inline_write_data(path, "");
}

void inline_add_button(const char *label) {
    uint32_t child = slot_button_text;
    inline_add_basic(slot_button, "apply", "Button");
    inline_set_text(slot_button, 0, "variant", "primary");
    inline_add_basic(slot_button_text, "apply_t", "Text");
    inline_set_text(slot_button_text, 0, "text", label);
    inline_set_children(slot_button, &child, 1);
}

void inline_open_form(uint32_t width, uint32_t height, uint32_t scale) {
    inline_start_page(width, height, scale);
    inline_add_basic(slot_root, "root", "Column");
    inline_add_form(slot_form, "form", form_kind);
    inline_set_number(slot_form, 0, layout_inline);
}

void inline_finish_form(const uint32_t *kids, uint32_t count) {
    uint32_t root_kid = slot_form;
    inline_set_children(slot_root, &root_kid, 1);
    inline_set_children(slot_form, kids, count);
    jui_engine_frame(&engine);
}

void inline_build_fields_form(FormCase spec) {
    static const char *const labels[] = {"Query", "Status", "Owner", "City", "Tag"};
    static const char *const paths[] = {"/q", "/s", "/o", "/c", "/t"};
    uint32_t kids[five_fields + 1];
    inline_open_form(spec.width, 900, spec.scale);
    for (uint32_t i = 0; i < spec.count; i++) {
        const char *error = i == spec.error_index ? spec.error_text : 0;
        inline_add_labeled_field(i, labels[i], paths[i], error);
        kids[i] = slot_item_base + i;
    }
    uint32_t total = spec.count;
    if (spec.button_label != 0) {
        inline_add_button(spec.button_label);
        kids[total] = slot_button;
        total++;
    }
    inline_finish_form(kids, total);
}
