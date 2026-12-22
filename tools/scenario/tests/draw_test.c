#include <string.h>

#include "tools/scenario/fonts/fonts.h"
#include "core/draw/draw.h"
#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "records/records.h"
#include "render/raster/raster.h"

enum {
    atlas_side = 256,
    capacity = 512,
    buffer_bytes = 4096
};

static JuiEngine engine;
static RecordsWriter writer;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static uint8_t texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct render_instance storage[capacity];
static JuiDrawing drawing;

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void apply(void) {
    if (records_writer_finish(&writer) > 0) {
        JuiBytes record = {buffer, writer.used};
        jui_engine_apply(&engine, record);
    }
    records_writer_open(&writer, buffer, sizeof buffer, 1);
}

static void component(uint32_t slot, const char *identifier, const char *type) {
    RecordsComponent *record = records_writer_start(&writer, records_kind_component, 0);
    record->component = slot;
    record->type = RECORDS_NONE;
    record->component_id = text(identifier);
    record->type_name = text(type);
    apply();
}

static void property(uint32_t slot, const char *key, const char *value) {
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = text(key);
    record->text = text(value);
    apply();
}

static void screen(void) {
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, sizeof buffer, 1);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    *viewport = (RecordsViewport){viewport->header, 0, 200, 80, 2048, 0};
    apply();
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    apply();
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface_id = text("main");
    apply();
    component(0, "root", "Button");
    property(0, "variant", "primary");
    static const uint32_t label[] = {1};
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = 1;
    children->key_name = text("child");
    children->list = records_writer_tail(&writer, label, sizeof label);
    apply();
    component(1, "label", "Text");
    property(1, "text", "Pay");
    jui_engine_frame(&engine);
}

static void draws_glyphs_at_device_scale(ctest_t *test) {
    screen();
    CHECK(test, text_atlas_reset(&atlas, texels, atlas_side));
    jui_draw_open(&drawing, &atlas);
    CHECK(test, scenario_fonts_load());
    CHECK(test, jui_draw_settle(&drawing, &engine, storage, capacity));
    CHECK_EQ_U64(test, drawing.list.surface.width, 200);
    CHECK(test, drawing.list.count >= 4);
    CHECK_EQ_U64(test, drawing.list.clear.alpha, 255);
    struct render_atlas view = text_atlas_view(&atlas);
    CHECK(test, raster_frame_digest(&drawing.list, &view) != 0);
}

static void labels_on_primary_buttons_are_inverse(ctest_t *test) {
    screen();
    uint32_t inverse = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        inverse += engine.frame.draws[i].kind == jui_draw_text && engine.frame.draws[i].style == sdk_style_inverse ? 1 : 0;
    }
    CHECK_EQ_U64(test, inverse, 1);
}

CTEST_SUITE("draw",
            { "draws_glyphs_at_device_scale", draws_glyphs_at_device_scale },
            { "labels_on_primary_buttons_are_inverse", labels_on_primary_buttons_are_inverse })
