#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/host/fonts.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { surface = 1, place_catalog = 1, place_hash = 0x7c07, record_room = 1024, cut_room = 256, cut_lines = 5, cut_step = 3, ellipsis_bytes = 3 };

static _Alignas(8) uint8_t record_bytes[record_room];
static RecordsWriter writer;
static uint32_t sequence;
static JuiEngine engine;

static void *begin(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, record_bytes, sizeof record_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static bool applied(void) {
    JuiBytes bytes = {record_bytes, records_writer_finish(&writer)};
    return jui_engine_apply(&engine, bytes) == jui_apply_ok;
}

static SdkSize place;

static SdkSize place_measure(SdkNode node, SdkSize max) {
    return sdk_child_count(node) > 0 && max > 0 ? place : 0;
}

static void place_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size > 0 ? place : 0);
}

static const SdkComponent place_components[] = {{0, place_measure, place_paint, 0, 0}};
static const SdkPackage place_package = {
    .abi_hash = sdk_abi_hash, .catalog_hash = place_hash, .component_count = 1, .components = place_components};

static bool hold_words(void) {
    static const uint32_t held[] = {1};
    RecordsChildren *children = begin(records_kind_children);
    children->surface = surface;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = 1;
    children->key_name = tail("children");
    children->list = records_writer_tail(&writer, held, sizeof held);
    return applied();
}

static bool open_place(void) {
    RecordsCatalog *catalog = begin(records_kind_catalog);
    catalog->catalog = place_catalog;
    catalog->catalog_hash = place_hash;
    catalog->catalog_id = tail("https://example.org/place.json");
    bool opened = applied() && jui_engine_register(&engine, &place_package) == jui_package_ok;
    RecordsComponent *component = begin(records_kind_component);
    component->surface = surface;
    component->component = 0;
    component->catalog = place_catalog;
    component->component_id = tail("root");
    opened = applied() && opened;
    return hold_words() && opened;
}

static bool open_surface(SdkSize room) {
    place = room;
    jui_engine_init(&engine);
    RecordsCatalog *catalog = begin(records_kind_catalog);
    catalog->catalog = 0;
    catalog->catalog_id = tail("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    bool opened = applied();
    RecordsSurfaceCreate *create = begin(records_kind_surface_create);
    create->surface = surface;
    create->catalog = 0;
    create->surface_id = tail("main");
    opened = applied() && opened;
    RecordsViewport *viewport = begin(records_kind_viewport);
    viewport->width = sdk_width(room);
    viewport->height = sdk_height(room);
    viewport->scale = jui_scale_unit;
    opened = applied() && opened;
    return open_place() && opened;
}

static bool show(const char *content, SdkSize room) {
    bool shown = open_surface(room);
    RecordsComponent *component = begin(records_kind_component);
    component->surface = surface;
    component->component = 1;
    component->catalog = 0;
    component->type = RECORDS_NONE;
    component->component_id = tail("words");
    component->type_name = tail("Text");
    shown = applied() && shown;
    RecordsProperty *property = begin(records_kind_property);
    property->surface = surface;
    property->component = 1;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = tail("text");
    property->text = tail(content);
    shown = applied() && shown;
    jui_engine_frame(&engine);
    return shown;
}

static uint32_t drawn_bytes(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_text) {
            return engine.frame.draws[i].text_length;
        }
    }
    return 0;
}

static bool cut_fits(const char *content, uint32_t bytes, SdkSize room) {
    static uint8_t text[cut_room];
    static const uint8_t mark[ellipsis_bytes] = {0xE2, 0x80, 0xA6};
    memcpy(text, content, bytes);
    memcpy(text + bytes, mark, sizeof mark);
    JuiBytes candidate = {text, bytes + ellipsis_bytes};
    SdkSize size = jui_host_text_size(candidate, sdk_style_body, sdk_width(room));
    return sdk_width(size) <= sdk_width(room) && sdk_height(size) <= sdk_height(room);
}

static uint32_t next_letter(const char *content, uint32_t byte) {
    byte++;
    while (((uint8_t)content[byte] & 0xC0) == 0x80) {
        byte++;
    }
    return byte;
}

static uint32_t last_cut(const char *content, SdkSize room) {
    uint32_t last = 0;
    for (uint32_t byte = 0; content[byte] != 0; byte = next_letter(content, byte)) {
        last = cut_fits(content, byte, room) ? byte : last;
    }
    return last;
}

static bool cut_is_right(const char *content, SdkSize room, uint32_t *cuts) {
    if (!show(content, room)) {
        return false;
    }
    bool whole = drawn_bytes() == strlen(content);
    *cuts += whole ? 0 : 1;
    return whole || drawn_bytes() == last_cut(content, room) + ellipsis_bytes;
}

static void the_cut_keeps_all_that_fits(ctest_t *test) {
    static const char *const contents[] = {"aaaa bbbb cccc dddd eeee ffff gggg hhhh", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa bb",
                                           "aaaa\nbbbb cccc\ndddd\n\neeee ffff gggg", "ok\nok\r\nok\tok\nok\n\nok\nok\nok",
                                           "абвг дежзи aaaa bbbb cccc"};
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, jui_fonts_add(jui_font_noto_regular + 1, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    uint32_t line = jui_host_token(sdk_token_line_height_body);
    uint32_t cuts = 0;
    for (uint32_t i = 0; i < sizeof contents / sizeof contents[0]; i++) {
        for (uint32_t width = line; width < line * cut_lines; width += cut_step) {
            CHECK(test, cut_is_right(contents[i], sdk_size(width, line * (1 + width % cut_lines)), &cuts));
        }
    }
    CHECK(test, cuts > cut_lines);
}

CTEST_SUITE("cut", {"the_cut_keeps_all_that_fits", the_cut_keeps_all_that_fits})
