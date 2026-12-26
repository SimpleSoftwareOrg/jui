#include <string.h>

#include "core/frame/editing.h"
#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "platform/native/packages/packages.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { viewport_width = 480, viewport_height = 320, unit_scale = 1024, unit = 64, word_x = 30, word_y = 40, far_x = 300, far_y = 280, held_us = 520000 };

static const char surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"Name\","
    "\"value\":{\"@path\":\"/name\"}}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"name\":\"abcdefgh\"}}}\n";
static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
static Protocol protocol;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[1024];

static bool shown(void) {
    uint32_t length = (uint32_t)strlen(surface);
    bool open = packages_protocol(&packages_of_app, &linked) && driver_start(&packages_of_app, material) && driver_atlas(NULL, driver_atlas_side);
    open = jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len) && open;
    protocol_open(&protocol, &linked.config);
    bool fed = protocol_feed(&protocol, (const uint8_t *)surface, length) == length;
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    return open && fed && driver_records(records, size) == size;
}

static void sized(void) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->scale = unit_scale;
    driver_input(scratch, records_writer_finish(&writer));
}

static void down(uint32_t number, int32_t left, int32_t top) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    record->time = 1000000 + number;
    record->phase = records_pointer_down;
    record->pointer = number;
    record->pos_x = left * unit;
    record->pos_y = top * unit;
    record->buttons = records_button_touch;
    driver_input(scratch, records_writer_finish(&writer));
}

static uint32_t selected(uint32_t fingers) {
    JuiEditState state = {0};
    uint32_t field = 0;
    bool ready = shown();
    sized();
    driver_begin(900000, 0);
    driver_frame();
    down(0, word_x, word_y);
    for (uint32_t number = 1; number < fingers; number++) {
        down(number, far_x, far_y);
    }
    driver_begin(1000000 + held_us, 0);
    driver_frame();
    bool edits = ready && driver_edit_state(&state, &field);
    return edits ? state.selection_end - state.selection_start : 0;
}

static void a_finger_that_rests_selects_a_word_beside_another(ctest_t *test) {
    CHECK_EQ_U64(test, selected(1), 8);
    CHECK_EQ_U64(test, selected(2), 8);
}

CTEST_SUITE("driver_fingers", {"a_finger_that_rests_selects_a_word_beside_another", a_finger_that_rests_selects_a_word_beside_another})
