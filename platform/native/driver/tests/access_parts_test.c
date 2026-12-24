#include <stdio.h>
#include <string.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "platform/native/packages/packages.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum {
    viewport_side = 1200,
    unit_scale = 1024,
    rows = 100,
    columns = 8,
    text_bytes = 32768,
    head_words = 12,
    position_words = 5,
    kept_cap = 512,
    turn_us = 16667,
    part_limit = 40
};

typedef struct {
    uint32_t node;
    uint32_t row;
} Kept;

static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
static Protocol protocol;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[1024];
static char page[text_bytes];
static uint32_t used;
static Kept kept[kept_cap];
static uint32_t kept_count;
static uint32_t grid;
static uint64_t clock_us;

static void put(const char *text) {
    int32_t length = snprintf(page + used, sizeof page - used, "%s", text);
    used += length > 0 ? (uint32_t)length : 0;
}

static void put_numbered(const char *before, uint32_t number, const char *after) {
    int32_t length = snprintf(page + used, sizeof page - used, "%s%u%s", before, number, after);
    used += length > 0 ? (uint32_t)length : 0;
}

static void write_page(void) {
    used = 0;
    put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"t\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n");
    put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"t\",\"components\":[");
    for (uint32_t i = 0; i < columns; i++) {
        put_numbered("{\"id\":\"c", i, "\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"component\":\"DataColumn\",");
        put("\"field\":\"name\",\"title\":\"Name\"},");
    }
    put("{\"id\":\"root\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"component\":\"DataGrid\",\"rows\":{\"@path\":\"/rows\"},\"children\":[");
    for (uint32_t i = 0; i < columns; i++) {
        put_numbered(i == 0 ? "\"c" : ",\"c", i, "\"");
    }
    put("]}]}}\n{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"t\",\"value\":{\"rows\":[");
    for (uint32_t i = 0; i < rows; i++) {
        put_numbered(i == 0 ? "{\"name\":\"Name " : ",{\"name\":\"Name ", i, "\"}");
    }
    put("]}}}\n");
}

static bool show(void) {
    if (!packages_protocol(&packages_of_app, &linked) || !driver_start(&packages_of_app, material)) {
        return false;
    }
    write_page();
    protocol_open(&protocol, &linked.config);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)page, used);
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    uint32_t taken = driver_records(records, size);
    protocol_records_drained(&protocol, taken);
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    viewport->width = viewport_side;
    viewport->height = viewport_side;
    viewport->scale = unit_scale;
    driver_input(scratch, records_writer_finish(&writer));
    kept_count = 0;
    return fed == used && taken == size && size > 0;
}

static void keep(uint32_t node, uint32_t row) {
    uint32_t place = 0;
    while (place < kept_count && kept[place].node != node) {
        place++;
    }
    if (place < kept_cap) {
        kept[place] = (Kept){node, row};
        kept_count += place == kept_count ? 1 : 0;
    }
}

static uint32_t take(const uint8_t *bytes) {
    uint32_t words[head_words + position_words];
    memcpy(words, bytes, sizeof words);
    bool placed = (words[4] & sdk_a11y_positioned) != 0;
    bool told = placed && words[3] == sdk_role_row && (words[4] & (sdk_a11y_hidden | sdk_a11y_removed)) == 0;
    grid = words[3] == sdk_role_grid ? words[0] : grid;
    keep(words[0], told ? words[head_words] : 0);
    uint32_t text = words[9] + words[10] + words[11];
    return (head_words + (placed ? position_words : 0) + (text + 3) / 4) * 4;
}

static bool part(void) {
    clock_us += turn_us;
    driver_begin(clock_us, 1);
    driver_frame();
    (void)driver_paint(false);
    uint32_t length = 0;
    const uint8_t *bytes = driver_access(&length);
    for (uint32_t place = 4; place < length;) {
        place += take(bytes + place);
    }
    return driver_access_more();
}

static bool unbroken(uint32_t *first, uint32_t *last) {
    uint32_t count = 0;
    *first = UINT32_MAX;
    *last = 0;
    for (uint32_t i = 0; i < kept_count; i++) {
        if (kept[i].row != 0) {
            count++;
            *first = kept[i].row < *first ? kept[i].row : *first;
            *last = kept[i].row > *last ? kept[i].row : *last;
        }
    }
    return count > 0 && *last - *first + 1 == count;
}

static void scroll_on(void) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsA11yAction *asked = records_writer_start(&writer, records_kind_a11y_action, RECORDS_NONE);
    asked->node = grid;
    asked->action = records_a11y_scroll_forward;
    driver_input(scratch, records_writer_finish(&writer));
}

static uint32_t rest(void) {
    uint32_t parts = 1;
    while (part() && parts < part_limit) {
        parts++;
    }
    return parts;
}

static void a_table_read_on_is_whole_only_after_the_last_part(ctest_t *test) {
    CHECK(test, show());
    CHECK(test, driver_atlas(NULL, driver_atlas_side));
    CHECK(test, jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len));
    uint32_t parts = rest();
    CHECK_EQ_U64(test, driver_report().refused, 0);
    CHECK(test, parts > 1);
    uint32_t first = 0;
    uint32_t stood = 0;
    CHECK(test, unbroken(&first, &stood));
    uint32_t last = 0;
    scroll_on();
    CHECK(test, part());
    CHECK(test, !unbroken(&first, &last));
    CHECK(test, driver_next_at(true) != UINT64_MAX);
    CHECK(test, rest() < part_limit);
    CHECK(test, unbroken(&first, &last));
    CHECK(test, first <= stood && last > stood);
    CHECK(test, !part());
}

CTEST_SUITE("access_parts", {"a_table_read_on_is_whole_only_after_the_last_part", a_table_read_on_is_whole_only_after_the_last_part})
