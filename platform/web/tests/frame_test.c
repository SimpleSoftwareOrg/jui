#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "platform/web/host/host.h"
#include "records/records.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { call_limit = 64, screen_records = 5 };

static RecordsWriter writer;
static uint32_t used;
static uint32_t draws;
static uint32_t tiles;
static uint32_t tiles_after_draw;
static uint32_t last_draw_count;

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void end(void) {
    used = records_writer_finish(&writer) > 0 ? writer.used : 0;
}

static void put_surface(void) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    RecordsViewport *viewport = start(records_kind_viewport);
    viewport->width = 200;
    viewport->height = 100;
    viewport->scale = 1024;
    end();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    end();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    end();
}

static void put_text(const char *words) {
    RecordsComponent *component = start(records_kind_component);
    component->type = RECORDS_NONE;
    component->component_id = text("root");
    component->type_name = text("Text");
    end();
    RecordsProperty *property = start(records_kind_property);
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = text("text");
    property->text = text(words);
    end();
}

static void take_commands(void) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        uint32_t operation = commands[i * host_command_words];
        tiles_after_draw += operation == host_op_atlas_tile && draws > 0 ? 1 : 0;
        tiles += operation == host_op_atlas_tile ? 1 : 0;
        last_draw_count = operation == host_op_draw ? commands[i * host_command_words + 2] : last_draw_count;
        draws += operation == host_op_draw ? 1 : 0;
    }
}

static uint32_t run_until_idle(void) {
    draws = 0;
    tiles = 0;
    tiles_after_draw = 0;
    uint32_t calls = 0;
    for (uint32_t answer = jui_web_frame(); answer != 0 && calls < call_limit; answer = jui_web_frame()) {
        take_commands();
        calls++;
    }
    take_commands();
    return calls;
}

static void open_with_font(ctest_t *test) {
    jui_web_start();
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    put_surface();
    put_text("Total Pay");
    CHECK_EQ_U64(test, jui_web_accept(used), screen_records);
}

static void draws_text_only_once_its_glyphs_are_in_the_atlas(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    CHECK(test, tiles > 0);
    CHECK_EQ_U64(test, draws, 1);
    CHECK_EQ_U64(test, tiles_after_draw, 0);
    CHECK(test, last_draw_count > 1);
}

static void new_letters_arrive_before_the_frame_that_shows_them(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    put_text("Quiz");
    CHECK_EQ_U64(test, jui_web_accept(used), 2);
    CHECK(test, run_until_idle() < call_limit);
    CHECK(test, tiles > 0);
    CHECK_EQ_U64(test, draws, 1);
    CHECK_EQ_U64(test, tiles_after_draw, 0);
}

CTEST_SUITE("web_frame",
            { "draws_text_only_once_its_glyphs_are_in_the_atlas", draws_text_only_once_its_glyphs_are_in_the_atlas },
            { "new_letters_arrive_before_the_frame_that_shows_them", new_letters_arrive_before_the_frame_that_shows_them })
