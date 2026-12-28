#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "records/records.h"

enum {
    buffer_bytes = 512,
    program_bytes = 256,
    view_width = 800,
    view_height = 600,
    probe_catalog = 1,
    probe_hash = 0x51ab0001,
    probe_count = 16,
    slot_root = 0,
    slot_probe = 1,
    slot_first = 2,
    slot_second = 3,
    slot_inner = 4,
    slot_button_text = 5,
    slot_max = 12
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char probe_id[] = "io.example.probe.label_space";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t seen_above[probe_count];
static uint32_t seen_count;

static RecordsSpan tail_str(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void *open_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void apply(void) {
    uint32_t used = records_writer_finish(&writer) > 0 ? writer.used : 0;
    (void)jui_engine_apply(&engine, (JuiBytes){buffer, used});
}

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    (void)max;
    seen_count = sdk_child_count(node);
    for (uint32_t i = 0; i < seen_count && i < probe_count; i++) {
        seen_above[i] = sdk_label_space(sdk_child(node, i));
    }
    return sdk_size(view_width, 40);
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

static const SdkComponent probe_components[] = {
    {0, probe_measure, probe_paint, 0, 0},
};

static const SdkPackage probe_package = {
    .abi_hash = sdk_abi_hash,
    .catalog_hash = probe_hash,
    .component_count = 1,
    .components = probe_components,
};

static void set_prefs(uint32_t scale) {
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = view_width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    apply();
    RecordsPreferences *prefs = open_record(records_kind_preferences);
    prefs->scheme = records_scheme_light;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = scale & UINT16_MAX;
    apply();
}

static void start_probe(uint32_t scale) {
    sequence = 0;
    seen_count = 0;
    jui_engine_init(&engine);
    RecordsCatalog *basic = open_record(records_kind_catalog);
    basic->catalog = 0;
    basic->catalog_id = tail_str(basic_id);
    apply();
    RecordsCatalog *probe = open_record(records_kind_catalog);
    probe->catalog = probe_catalog;
    probe->catalog_hash = probe_hash;
    probe->catalog_id = tail_str(probe_id);
    apply();
    (void)jui_engine_register(&engine, &probe_package);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = 0;
    surface->surface_id = tail_str("main");
    apply();
    set_prefs(scale);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *component = open_record(records_kind_component);
    component->component = slot;
    component->catalog = 0;
    component->type = RECORDS_NONE;
    component->component_id = tail_str(name);
    component->type_name = tail_str(type);
    apply();
}

static void add_probe(uint32_t slot, const char *name) {
    RecordsComponent *component = open_record(records_kind_component);
    component->component = slot;
    component->catalog = probe_catalog;
    component->type = 0;
    component->component_id = tail_str(name);
    apply();
}

static void set_text(uint32_t slot, const char *key, const char *value) {
    RecordsProperty *property = open_record(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = tail_str(key);
    property->text = tail_str(value);
    apply();
}

static void set_bound(uint32_t slot, const char *key, const char *path) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsProperty *property = open_record(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_program;
    property->key_name = tail_str(key);
    property->text = records_writer_tail(&writer, program, length);
    apply();
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *list = open_record(records_kind_children);
    list->component = slot;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = count;
    list->key_name = tail_str("children");
    list->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply();
}

static void write_text(const char *path, const char *value) {
    RecordsDataWrite *write = open_record(records_kind_data_write);
    write->value = records_value_string;
    write->path = tail_str(path);
    write->text = tail_str(value);
    apply();
}

static void finish_probe(const uint32_t *kids, uint32_t count) {
    uint32_t root_kid = slot_probe;
    add_basic(slot_root, "root", "Column");
    add_probe(slot_probe, "probe");
    set_children(slot_probe, kids, count);
    set_children(slot_root, &root_kid, 1);
    jui_engine_frame(&engine);
}

static uint32_t expected_above(void) {
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

static void four_labeled_inputs_return_line_and_gap(ctest_t *test) {
    static const char *const types[] = {"TextField", "DateTimeInput", "Slider", "ChoicePicker"};
    for (uint32_t scale = 100; scale <= 200; scale += 100) {
        for (uint32_t i = 0; i < sizeof types / sizeof types[0]; i++) {
            uint32_t kids[] = {slot_first, slot_second};
            start_probe(scale);
            add_basic(slot_first, "with_label", types[i]);
            set_text(slot_first, "label", "Name");
            add_basic(slot_second, "without_label", types[i]);
            finish_probe(kids, 2);
            CHECK_EQ_U64(test, seen_above[0], expected_above());
            CHECK_EQ_U64(test, seen_above[1], 0);
        }
    }
}

static void non_field_parts_return_zero(ctest_t *test) {
    uint32_t btn_kid = slot_button_text;
    uint32_t kids[] = {slot_first, slot_second, slot_inner};
    start_probe(100);
    add_basic(slot_first, "chk", "CheckBox");
    set_text(slot_first, "label", "Accept");
    add_basic(slot_second, "txt", "Text");
    set_text(slot_second, "text", "Hello");
    add_basic(slot_inner, "btn", "Button");
    add_basic(slot_button_text, "btn_t", "Text");
    set_text(slot_button_text, "text", "Go");
    set_children(slot_inner, &btn_kid, 1);
    finish_probe(kids, 3);
    CHECK_EQ_U64(test, seen_above[0], 0);
    CHECK_EQ_U64(test, seen_above[1], 0);
    CHECK_EQ_U64(test, seen_above[2], 0);
}

static void containers_and_other_catalogs_return_zero(ctest_t *test) {
    uint32_t wrapped = slot_inner;
    uint32_t kids[] = {slot_first, slot_second, slot_max};
    start_probe(100);
    add_basic(slot_inner, "tf", "TextField");
    set_text(slot_inner, "label", "Inner");
    add_basic(slot_first, "row", "Row");
    set_children(slot_first, &wrapped, 1);
    add_basic(slot_second, "card", "Card");
    set_children(slot_second, &wrapped, 1);
    add_probe(slot_max, "other");
    set_text(slot_max, "label", "Other");
    finish_probe(kids, 3);
    CHECK_EQ_U64(test, seen_above[0], 0);
    CHECK_EQ_U64(test, seen_above[1], 0);
    CHECK_EQ_U64(test, seen_above[2], 0);
    CHECK_EQ_U64(test, sdk_label_space(sdk_node_none), 0);
}

static void bound_label_changes_live(ctest_t *test) {
    uint32_t kids[] = {slot_first};
    start_probe(100);
    add_basic(slot_first, "tf", "TextField");
    set_bound(slot_first, "label", "/lbl");
    write_text("/lbl", "");
    finish_probe(kids, 1);
    CHECK_EQ_U64(test, seen_above[0], 0);
    write_text("/lbl", "Name");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, seen_above[0], expected_above());
    write_text("/lbl", "");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, seen_above[0], 0);
}

CTEST_SUITE("label_space",
            { "four_labeled_inputs_return_line_and_gap", four_labeled_inputs_return_line_and_gap },
            { "non_field_parts_return_zero", non_field_parts_return_zero },
            { "containers_and_other_catalogs_return_zero", containers_and_other_catalogs_return_zero },
            { "bound_label_changes_live", bound_label_changes_live })
