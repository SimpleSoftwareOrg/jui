#include <string.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "platform/native/packages/packages.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { viewport_width = 480, viewport_height = 320, unit_scale = 1024 };

static const char surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"go\",\"context\":{}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go\"}]}}\n";
static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
static Protocol protocol;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[1024];

static void sized(void) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->scale = unit_scale;
    driver_input(scratch, records_writer_finish(&writer));
}

static bool started(void) {
    bool open = packages_protocol(&packages_of_app, &linked) && driver_start(&packages_of_app, material) && driver_atlas(NULL, driver_atlas_side);
    driver_font_noted(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
    return open && jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
}

static bool shown(void) {
    uint32_t length = (uint32_t)strlen(surface);
    protocol_open(&protocol, &linked.config);
    bool fed = protocol_feed(&protocol, (const uint8_t *)surface, length) == length;
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    return fed && size > 0 && driver_records(records, size) == size;
}

static void a_driver_without_a_recorder_draws_and_has_no_ring(ctest_t *test) {
    CHECK(test, started());
    CHECK(test, shown());
    sized();
    driver_begin(0, 0);
    driver_frame();
    CHECK(test, driver_paint(false)->count > 0);
    CHECK_EQ_U64(test, driver_report().refused, 0);
    CHECK(test, driver_replay() == NULL);
}

static void it_restores_no_snapshot(ctest_t *test) {
    JuiReplayEntry entry = {0};
    CHECK(test, started());
    driver_bind(UINT32_MAX);
    CHECK(test, !driver_snapshot(&entry));
}

CTEST_SUITE("driver_plain", {"a_driver_without_a_recorder_draws_and_has_no_ring", a_driver_without_a_recorder_draws_and_has_no_ring},
            {"it_restores_no_snapshot", it_restores_no_snapshot})
