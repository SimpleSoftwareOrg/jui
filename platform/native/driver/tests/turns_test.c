#include <string.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "platform/native/packages/packages.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { viewport_width = 480, viewport_height = 320, unit_scale = 1024, pointer_unit = 64, texel_bytes = 4, display_us = 16667, turn_limit = 2000 };

static const char button_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"button\",\"context\":{}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go now\"}]}}\n";
static const char field_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"f\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"f\",\"components\":[{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"Name\","
    "\"value\":{\"@path\":\"/name\"}}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"f\",\"value\":{\"name\":\"\xd0\xbf\xd1\x80\"}}}\n";
static const char rows_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"r\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"r\",\"components\":[{\"id\":\"root\",\"component\":\"List\","
    "\"children\":{\"path\":\"/rows\",\"componentId\":\"row\"}},{\"id\":\"row\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"r\",\"value\":{\"rows\":["
    "{\"name\":\"Row 00\"},{\"name\":\"Row 01\"},{\"name\":\"Row 02\"},{\"name\":\"Row 03\"},{\"name\":\"Row 04\"},{\"name\":\"Row 05\"},"
    "{\"name\":\"Row 06\"},{\"name\":\"Row 07\"},{\"name\":\"Row 08\"},{\"name\":\"Row 09\"},{\"name\":\"Row 10\"},{\"name\":\"Row 11\"},"
    "{\"name\":\"Row 12\"},{\"name\":\"Row 13\"},{\"name\":\"Row 14\"},{\"name\":\"Row 15\"},{\"name\":\"Row 16\"},{\"name\":\"Row 17\"},"
    "{\"name\":\"Row 18\"},{\"name\":\"Row 19\"},{\"name\":\"Row 20\"},{\"name\":\"Row 21\"},{\"name\":\"Row 22\"},{\"name\":\"\xe6\x9d\xb1\xe4\xba\xac\"}"
    "]}}}\n";
static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
static Protocol protocol;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[1024];
static uint8_t texels[(size_t)driver_atlas_side * driver_atlas_side * texel_bytes];
static uint64_t host_clock;
static uint32_t host_turns;
static uint32_t host_frames;

static bool show(const char *jsonl) {
    if (!packages_protocol(&packages_of_app, &linked) || !driver_start(&packages_of_app, material)) {
        return false;
    }
    protocol_open(&protocol, &linked.config);
    uint32_t length = (uint32_t)strlen(jsonl);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)jsonl, length);
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    uint32_t used = driver_records(records, size);
    protocol_records_drained(&protocol, used);
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->scale = unit_scale;
    driver_input(scratch, records_writer_finish(&writer));
    return fed == length && used == size && size > 0;
}

static bool with_font(uint8_t *atlas_texels) {
    bool reset = driver_atlas(atlas_texels, driver_atlas_side);
    return reset && jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
}

static void touch(uint32_t phase, uint32_t down) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *finger = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    finger->time = host_clock;
    finger->phase = phase;
    finger->pointer = 1;
    finger->pos_x = 100 * pointer_unit;
    finger->pos_y = (int32_t)(down * pointer_unit);
    finger->buttons = phase == records_pointer_up ? 0 : 1;
    driver_input(scratch, records_writer_finish(&writer));
}

static bool host_turn(void) {
    driver_begin(host_clock, 1);
    driver_frame();
    host_turns++;
    bool draws = !driver_still();
    if (draws) {
        host_frames++;
        (void)driver_paint(true);
    }
    uint32_t length = 0;
    (void)driver_access(&length);
    return draws;
}

static void sleep_until_rest(ctest_t *test) {
    for (uint32_t turns = 0; driver_next_at(true) != UINT64_MAX && turns < turn_limit; turns++) {
        uint64_t next = driver_next_at(true);
        CHECK(test, next >= host_clock);
        host_clock = next > host_clock ? next : host_clock + display_us;
        (void)host_turn();
    }
    CHECK_EQ_U64(test, driver_next_at(true), UINT64_MAX);
}

static void flick(void) {
    touch(records_pointer_down, 300);
    for (uint32_t step = 1; step <= 6; step++) {
        host_clock += display_us;
        touch(records_pointer_move, 300 - step * 25);
        (void)host_turn();
    }
    touch(records_pointer_up, 150);
    (void)host_turn();
}

static void a_glide_asks_for_each_frame_and_then_for_none(ctest_t *test) {
    CHECK(test, show(rows_surface));
    CHECK(test, with_font(texels));
    host_clock = display_us;
    (void)host_turn();
    sleep_until_rest(test);
    flick();
    CHECK_EQ_U64(test, driver_next_at(false), UINT64_MAX);
    host_turns = 0;
    host_frames = 0;
    sleep_until_rest(test);
    CHECK(test, host_frames >= 10);
    CHECK(test, host_turns <= host_frames + 10);
    CHECK(test, !host_turn());
}

static void a_picture_that_stays_waits_before_it_looks_again(ctest_t *test) {
    CHECK(test, show(rows_surface));
    CHECK(test, with_font(texels));
    host_clock = display_us;
    (void)host_turn();
    flick();
    CHECK(test, driver_next_at(true) <= host_clock + display_us);
    host_clock += display_us;
    CHECK(test, host_turn());
    CHECK(test, driver_next_at(true) <= host_clock);
    CHECK(test, !host_turn());
    CHECK(test, driver_next_at(true) > host_clock && driver_next_at(true) <= host_clock + display_us);
}

static void glyphs_still_missing_ask_for_a_frame(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    (void)driver_paint(false);
    struct text_atlas_upload tile;
    uint32_t tiles = 0;
    while (driver_tile(&tile)) {
        tiles++;
    }
    CHECK(test, tiles > 0 && driver_tiles_done());
    CHECK(test, driver_next_at(true) != UINT64_MAX);
    CHECK_EQ_U64(test, driver_next_at(false), UINT64_MAX);
}

static uint32_t root_node(void) {
    uint32_t length = 0;
    uint32_t node = 0;
    const uint8_t *bytes = driver_access(&length);
    memcpy(&node, bytes + sizeof node, sizeof node);
    return length > sizeof node ? node : 0;
}

static uint32_t keyboard_after_action(uint32_t node, uint32_t action) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsA11yAction *asked = records_writer_start(&writer, records_kind_a11y_action, RECORDS_NONE);
    asked->node = node;
    asked->action = action;
    driver_input(scratch, records_writer_finish(&writer));
    driver_frame();
    (void)driver_paint(false);
    return driver_keyboard();
}

static void a_click_of_an_assistive_tool_shows_the_keyboard_again(ctest_t *test) {
    CHECK(test, show(field_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    (void)driver_paint(false);
    uint32_t node = root_node();
    CHECK_EQ_U64(test, driver_keyboard(), driver_keyboard_keep);
    CHECK_EQ_U64(test, keyboard_after_action(node, records_a11y_focus), driver_keyboard_show);
    CHECK_EQ_U64(test, keyboard_after_action(node, records_a11y_focus), driver_keyboard_keep);
    CHECK_EQ_U64(test, keyboard_after_action(node, records_a11y_activate), driver_keyboard_show);
}

CTEST_SUITE("driver_turns", {"a_glide_asks_for_each_frame_and_then_for_none", a_glide_asks_for_each_frame_and_then_for_none},
            {"a_picture_that_stays_waits_before_it_looks_again", a_picture_that_stays_waits_before_it_looks_again},
            {"glyphs_still_missing_ask_for_a_frame", glyphs_still_missing_ask_for_a_frame},
            {"a_click_of_an_assistive_tool_shows_the_keyboard_again", a_click_of_an_assistive_tool_shows_the_keyboard_again})
