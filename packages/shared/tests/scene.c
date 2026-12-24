#include "scene.h"

#include <stdio.h>
#include <string.h>

#include "packages/shared/shared.h"
#include "records/records.h"

enum {
    basic_catalog = 0,
    part_catalog = 1,
    probe_hash = 1700,
    root_slot = 0,
    part_slot = 1,
    record_bytes = 1024,
    path_bytes = 64,
    view_width = 400,
    view_height = 300
};

static const char part_catalog_name[] = "io.github.simplesoftwareorg.jui.part.v1";
static const char basic_catalog_name[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[record_bytes];
static uint8_t program[record_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t refused;

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, scene_probe_label, max);
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, scene_probe_label, point, size);
}

static const SdkComponent probe_parts[] = {{.measure = probe_measure, .paint = probe_paint}};
static const SdkPackage probe = {.abi_hash = sdk_abi_hash, .catalog_hash = probe_hash, .component_count = 1, .components = probe_parts};

const SdkPackage *scene_probe(void) {
    return &probe;
}

static uint32_t length_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length += 1;
    }
    return length;
}

static void *begin(uint32_t kind) {
    sequence += 1;
    records_writer_open(&writer, buffer, record_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail(const char *text) {
    return records_writer_tail(&writer, text, length_of(text));
}

static void finish(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    JuiApplyStatus status = jui_engine_apply(&engine, bytes);
    refused += status != jui_apply_ok ? 1 : 0;
}

static void catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *record = begin(records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = tail(name);
    finish();
}

JuiPackageStatus scene_register(const SdkPackage *package, uint64_t catalog_hash) {
    jui_engine_init(&engine);
    sequence = 0;
    refused = 0;
    catalog(basic_catalog, basic_catalog_name, 0);
    catalog(part_catalog, part_catalog_name, catalog_hash);
    return jui_engine_register(&engine, package);
}

static void surface(void) {
    RecordsSurfaceCreate *record = begin(records_kind_surface_create);
    record->catalog = basic_catalog;
    record->surface_id = tail("main");
    finish();
    RecordsViewport *viewport = begin(records_kind_viewport);
    viewport->width = view_width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    finish();
}

static void root_child(void) {
    static const uint32_t children[] = {part_slot};
    RecordsChildren *record = begin(records_kind_children);
    record->component = root_slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = tail("children");
    record->list = records_writer_tail(&writer, children, sizeof children);
    finish();
}

static void components(uint32_t kind) {
    RecordsComponent *root = begin(records_kind_component);
    root->component = root_slot;
    root->type = RECORDS_NONE;
    root->component_id = tail("root");
    root->type_name = tail("Column");
    finish();
    RecordsComponent *part = begin(records_kind_component);
    part->component = part_slot;
    part->catalog = part_catalog;
    part->type = kind;
    part->component_id = tail("part");
    finish();
    root_child();
}

void scene_open(const SdkPackage *package, uint32_t kind) {
    JuiPackageStatus status = scene_register(package, package->catalog_hash);
    refused += status != jui_package_ok ? 1 : 0;
    surface();
    components(kind);
}

static RecordsProperty *property(uint32_t slot, uint32_t value) {
    RecordsProperty *record = begin(records_kind_property);
    record->component = part_slot;
    record->key = slot;
    record->value = value;
    return record;
}

void scene_text(uint32_t slot, const char *text) {
    RecordsProperty *record = property(slot, records_value_string);
    record->text = tail(text);
    finish();
}

void scene_number(uint32_t slot, double number) {
    property(slot, records_value_number)->number = number;
    finish();
}

void scene_bound(uint32_t slot, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, length_of(path));
    uint32_t length = records_program_finish(&program_writer, program, record_bytes);
    RecordsProperty *record = property(slot, records_value_program);
    record->text = records_writer_tail(&writer, program, length);
    finish();
}

static RecordsDataWrite *data(const char *path, uint32_t value) {
    RecordsDataWrite *record = begin(records_kind_data_write);
    record->value = value;
    record->path = tail(path);
    return record;
}

void scene_data_text(const char *path, const char *text) {
    RecordsDataWrite *record = data(path, records_value_string);
    record->text = tail(text);
    finish();
}

void scene_data_number(const char *path, double number) {
    data(path, records_value_number)->number = number;
    finish();
}

static void container(const char *path, uint32_t value) {
    RecordsDataWrite *record = data(path, value);
    refused += record->value != value ? 1 : 0;
    finish();
}

static void row_path(char *path, uint32_t row, const char *field) {
    int length = snprintf(path, path_bytes, "/rows/%u%s%s", row, field[0] != 0 ? "/" : "", field);
    refused += length < 0 || length >= path_bytes ? 1 : 0;
}

void scene_rows(const char *field, const char *const *words, uint32_t count) {
    char path[path_bytes] = {0};
    container("/rows", records_value_array);
    for (uint32_t row = 0; row < count; row++) {
        row_path(path, row, "");
        container(path, records_value_object);
        row_path(path, row, field);
        scene_data_text(path, words[row]);
    }
}

SdkNode scene_node(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t row = jui_component_row(&engine.tables, part_slot);
    for (uint32_t node = 0; refused == 0 && node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return sdk_node_none;
}

bool scene_draws_only(const char *text) {
    if (scene_node() == sdk_node_none || engine.frame.draw_count != 1) {
        return false;
    }
    JuiBytes drawn = jui_engine_draw_text(&engine, &engine.frame.draws[0]);
    return engine.frame.draws[0].kind == jui_draw_text && drawn.length == length_of(text) && memcmp(drawn.bytes, text, drawn.length) == 0;
}
