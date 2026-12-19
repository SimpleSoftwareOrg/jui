#include <string.h>

#include "core/core.h"
#include "ctest/ctest.h"
#include "platform/web/host/host.h"
#include "records/records.h"
#include "tools/scenario/fonts/fonts.h"

enum {
    frame_limit = 256,
    half_mask = 0xffff
};

static RecordsWriter writer;
static uint32_t used;
static uint32_t tiles;
static uint32_t largest;
static uint32_t frames;
static uint32_t parts;
static uint32_t drawn_to;
static uint32_t whole;
static bool in_order;

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void end(void) {
    used = records_writer_finish(&writer) > 0 ? writer.used : 0;
}

static void put_screen_of(const char *words, uint32_t width, uint32_t height) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    RecordsViewport *viewport = start(records_kind_viewport);
    *viewport = (RecordsViewport){viewport->header, 0, width, height, 2048, 0};
    end();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    end();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    end();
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

static void put_screen(void) {
    put_screen_of("Hello, Здравей", 240, 80);
}

static void note_part(const uint32_t *row) {
    uint32_t first = row[4] & half_mask;
    uint32_t total = row[4] >> host_half_bits;
    in_order = in_order && first == (first == 0 ? 0 : drawn_to) && first + row[2] <= total;
    parts = first == 0 ? 1 : parts + 1;
    drawn_to = first + row[2];
    whole = total;
}

static void take_tiles(void) {
    const uint32_t *rows = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t *row = rows + i * host_command_words;
        if (row[0] == host_op_draw) {
            note_part(row);
        }
        bool tile = row[0] == host_op_atlas_tile;
        tiles += tile ? 1 : 0;
        largest = tile && (row[3] & half_mask) * (row[3] >> host_half_bits) > largest ? (row[3] & half_mask) * (row[3] >> host_half_bits) : largest;
    }
}

static void run_frames(void) {
    frames = 0;
    uint32_t answer = jui_web_frame();
    take_tiles();
    while ((answer & (jui_core_frame_again | jui_core_frame_batch)) != 0 && frames < frame_limit) {
        answer = jui_web_frame();
        take_tiles();
        frames++;
    }
}

static void glyphs_go_up_as_tiles(ctest_t *test) {
    jui_web_start();
    CHECK(test, scenario_fonts_load());
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    tiles = 0;
    largest = 0;
    run_frames();
    CHECK(test, frames > 0 && frames < frame_limit);
    CHECK(test, tiles > 0);
    CHECK(test, largest * text_atlas_texel_bytes <= jui_core_upload_bytes);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
}

static void fonts_come_only_from_the_driver(ctest_t *test) {
    jui_web_start();
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    tiles = 0;
    run_frames();
    CHECK_EQ_U64(test, tiles, 0);
}

static void long_frames_go_up_in_parts(ctest_t *test) {
    static char words[1024];
    for (uint32_t i = 0; i + 1 < sizeof words; i++) {
        words[i] = i % 7 == 6 ? ' ' : (char)('a' + i % 26);
    }
    jui_web_start();
    CHECK(test, scenario_fonts_load());
    put_screen_of(words, 640, 480);
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    in_order = true;
    run_frames();
    CHECK(test, frames > 0 && frames < frame_limit);
    CHECK(test, in_order);
    CHECK(test, parts > 1);
    CHECK(test, whole > jui_core_instance_cap);
    CHECK_EQ_U64(test, drawn_to, whole);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
}

static void every_glyph_goes_up_once(ctest_t *test) {
    static const char glyphs[] = "100,000 rows, sent a window at a time Row 1 0 Row 2 37 Row 3 74 Row 4 111 Row 5 148 Row 6 185 Row 7 222 Row 8 259 Row 9 296";
    jui_web_start();
    CHECK(test, scenario_fonts_load());
    put_screen_of(glyphs, 640, 480);
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    tiles = 0;
    run_frames();
    CHECK(test, frames > 0 && frames < frame_limit);
    CHECK_EQ_U64(test, tiles, 23);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
}

CTEST_SUITE("web",
            { "every_glyph_goes_up_once", every_glyph_goes_up_once },
            { "long_frames_go_up_in_parts", long_frames_go_up_in_parts },
            { "glyphs_go_up_as_tiles", glyphs_go_up_as_tiles },
            { "fonts_come_only_from_the_driver", fonts_come_only_from_the_driver })
