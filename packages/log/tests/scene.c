#include "scene.h"

#include <string.h>

#include "packages/log/log.h"
#include "records/records.h"

static const char log_id[] = "io.github.simplesoftwareorg.jui.log.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint32_t scene_sequence = 1;
uint32_t scene_failures;

void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = log_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, log_id, (uint32_t)strlen(log_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void scene_apply(RecordsWriter *writer) {
    uint32_t length = records_writer_finish(writer);
    JuiBytes bytes = {buffer, length > 0 ? length : 0};
    scene_failures += jui_engine_apply(&engine, bytes) != jui_apply_ok ? 1 : 0;
}

static void *scene_start(RecordsWriter *writer, uint32_t kind) {
    records_writer_open(writer, buffer, buffer_bytes, scene_sequence++);
    return records_writer_start(writer, kind, 0);
}

static void scene_catalog(uint32_t slot, const char *identifier, uint64_t hash) {
    RecordsWriter writer;
    RecordsCatalog *record = scene_start(&writer, records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, identifier, (uint32_t)strlen(identifier));
    scene_apply(&writer);
}

static void scene_surface(void) {
    RecordsWriter writer;
    RecordsSurfaceCreate *record = scene_start(&writer, records_kind_surface_create);
    record->surface = 0;
    record->catalog = basic_slot;
    record->surface_id = records_writer_tail(&writer, "main", 4);
    scene_apply(&writer);
}

void scene_viewport_size(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = width;
    record->height = height;
    record->scale = jui_scale_unit;
    scene_apply(&writer);
}

static void scene_viewport(void) {
    scene_viewport_size(view_width, view_height);
}

typedef struct {
    uint32_t slot;
    uint32_t catalog;
    uint32_t type;
    const char *name;
    const char *type_name;
} SceneComponent;

static void scene_component(SceneComponent component) {
    RecordsWriter writer;
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0;
    record->component = component.slot;
    record->catalog = component.catalog;
    record->type = component.type;
    record->component_id = records_writer_tail(&writer, component.name, (uint32_t)strlen(component.name));
    record->type_name = records_writer_tail(&writer, component.type_name, (uint32_t)strlen(component.type_name));
    scene_apply(&writer);
}

void scene_property_number(uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
    scene_apply(&writer);
}

void scene_property_text(uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    scene_apply(&writer);
}

void scene_key(uint32_t named) {
    RecordsWriter writer;
    RecordsKey *record = scene_start(&writer, records_kind_key);
    record->phase = records_key_down;
    record->code = records_key_named_base + named;
    scene_apply(&writer);
}

void scene_scroll(int32_t delta_y) {
    RecordsWriter writer;
    RecordsPointer *record = scene_start(&writer, records_kind_pointer);
    record->phase = records_pointer_scroll;
    record->pos_x = 100;
    record->pos_y = 100;
    record->delta_y = delta_y;
    scene_apply(&writer);
}

static void scene_children(void) {
    static const uint32_t children[] = {log_component_slot};
    RecordsWriter writer;
    RecordsChildren *record = scene_start(&writer, records_kind_children);
    record->surface = 0;
    record->component = 0;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, children, sizeof children);
    scene_apply(&writer);
}

void scene_log_view(bool body_font, bool diff) {
    jui_engine_init(&engine);
    scene_failures = 0;
    scene_sequence = 1;
    scene_catalog(basic_slot, basic_id, 0);
    scene_catalog(log_slot, log_id, log_package()->catalog_hash);
    scene_failures += jui_engine_register(&engine, log_package()) != jui_package_ok ? 1 : 0;
    scene_surface();
    scene_viewport();
    scene_component((SceneComponent){0, basic_slot, RECORDS_NONE, "root", "Column"});
    scene_component((SceneComponent){log_component_slot, log_slot, log_view_kind, "out", ""});
    scene_children();
    scene_property_number(log_component_slot, log_font_property, body_font ? log_font_body : log_font_code);
    scene_property_number(log_component_slot, log_diff_property, diff ? 1 : 0);
}

JuiApplyStatus scene_append(const char *lines, uint32_t length, uint32_t count) {
    RecordsWriter writer;
    RecordsLogAppend *record = scene_start(&writer, records_kind_log_append);
    record->surface = 0;
    record->component = log_component_slot;
    record->count = count;
    record->lines = records_writer_tail(&writer, lines, length);
    uint32_t finished = records_writer_finish(&writer);
    JuiBytes bytes = {buffer, finished};
    return jui_engine_apply(&engine, bytes);
}
