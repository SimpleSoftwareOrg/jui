#include "ctest/ctest.h"
#include "packages/log/log.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    log_slot = 1,
    log_components = 1,
    buffer_bytes = 4096,
    basic_slot = 0,
    log_component_slot = 1,
    log_view_kind = 0,
    log_font_property = 3,
    log_diff_property = 4,
    log_font_code = 1,
    log_font_body = 2,
    view_width = 400,
    view_height = 400,
    log_diff_lines = 6
};

static const char log_id[] = "io.github.simplesoftwareorg.jui.log.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint32_t scene_sequence = 1;
static uint32_t scene_failures;

static void announce(uint64_t hash) {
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

static void scene_viewport(void) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = view_width;
    record->height = view_height;
    record->scale = jui_scale_unit;
    scene_apply(&writer);
}

static void scene_component(uint32_t slot, uint32_t catalog, uint32_t type, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = catalog;
    record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    scene_apply(&writer);
}

static void scene_property_number(uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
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

static void scene_log_view(bool body_font, bool diff) {
    jui_engine_init(&engine);
    scene_failures = 0;
    scene_sequence = 1;
    scene_catalog(basic_slot, basic_id, 0);
    scene_catalog(log_slot, log_id, log_package()->catalog_hash);
    scene_failures += jui_engine_register(&engine, log_package()) != jui_package_ok ? 1 : 0;
    scene_surface();
    scene_viewport();
    scene_component(0, basic_slot, RECORDS_NONE, "root", "Column");
    scene_component(log_component_slot, log_slot, log_view_kind, "out", "");
    scene_children();
    scene_property_number(log_component_slot, log_font_property, body_font ? log_font_body : log_font_code);
    scene_property_number(log_component_slot, log_diff_property, diff ? 1 : 0);
}

static JuiApplyStatus scene_append(const char *lines, uint32_t length, uint32_t count) {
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

static bool text_is(JuiBytes text, const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    return text.length == length && memcmp(text.bytes, expected, length) == 0;
}

static const JuiDraw *draw_of(const char *text) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_text && text_is(jui_engine_draw_text(&engine, draw), text)) {
            return draw;
        }
    }
    return 0;
}

static uint32_t style_of(const char *text) {
    const JuiDraw *draw = draw_of(text);
    return draw != 0 ? draw->style & sdk_pack_mask : UINT32_MAX;
}

static void paint_lines(const char *lines, uint32_t length, uint32_t count, bool body_font, bool diff) {
    scene_log_view(body_font, diff);
    scene_failures += scene_append(lines, length, count) != jui_apply_ok ? 1 : 0;
    jui_engine_frame(&engine);
}

static const char six_lines[] = "+added\0-removed\0#hash\0 plain\0letter\0\0";

static void the_descriptor_has_the_view(ctest_t *test) {
    const SdkPackage *package = log_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, log_components);
    CHECK(test, package->components[0].measure != 0 && package->components[0].paint != 0 && package->components[0].event != 0);
    CHECK_EQ_U64(test, package->function_count, 0);
}

static void the_core_binds_log_to_its_catalog(ctest_t *test) {
    announce(log_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_ok);
    CHECK(test, engine.packages[log_slot] == log_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(log_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_catalog);
    CHECK(test, engine.packages[log_slot] == 0);
}

static void diff_lines_take_the_added_and_removed_styles(ctest_t *test) {
    paint_lines(six_lines, sizeof six_lines - 1, log_diff_lines, false, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_added);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_removed);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_code);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_code);
    CHECK(test, draw_of("") == 0);
}

static void diff_false_keeps_the_code_style(ctest_t *test) {
    paint_lines(six_lines, sizeof six_lines - 1, log_diff_lines, false, false);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_code);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_code);
    CHECK(test, draw_of("") == 0);
}

static void body_font_with_diff_keeps_the_body_style(ctest_t *test) {
    paint_lines(six_lines, sizeof six_lines - 1, log_diff_lines, true, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_body);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_body);
    CHECK(test, draw_of("") == 0);
}

static void the_accessible_row_text_keeps_the_sign(ctest_t *test) {
    paint_lines(six_lines, sizeof six_lines - 1, log_diff_lines, false, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    const JuiFrame *frame = &engine.frame;
    CHECK_EQ_U64(test, frame->a11y_rows.count, log_diff_lines);
    static const char *const expected[] = {"+added", "-removed", "#hash", " plain", "letter", ""};
    for (uint32_t index = 0; index < log_diff_lines && index < frame->a11y_rows.count; index++) {
        const JuiA11yRow *row = &frame->a11y_rows.rows[index];
        JuiBytes text = {frame->text + row->text_offset, row->text_length};
        CHECK(test, text_is(text, expected[index]));
    }
}

CTEST_SUITE("log",
            { "the_descriptor_has_the_view", the_descriptor_has_the_view },
            { "the_core_binds_log_to_its_catalog", the_core_binds_log_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "diff_lines_take_the_added_and_removed_styles", diff_lines_take_the_added_and_removed_styles },
            { "diff_false_keeps_the_code_style", diff_false_keeps_the_code_style },
            { "body_font_with_diff_keeps_the_body_style", body_font_with_diff_keeps_the_body_style },
            { "the_accessible_row_text_keeps_the_sign", the_accessible_row_text_keeps_the_sign })
