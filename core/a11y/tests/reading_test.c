#include <string.h>

#include "core/a11y/a11y.h"
#include "ctest/ctest.h"

enum { rows_shown = 3, ways = sdk_a11y_reads_on | sdk_a11y_reads_back };

static JuiEngine engine;
static JuiA11yMirror mirror;

static void table(void) {
    memset(&engine, 0, sizeof engine);
    engine.scale = 1024;
    engine.focus.row = UINT32_MAX;
    JuiFrame *frame = &engine.frame;
    frame->nodes = 1;
    frame->row[0] = 1;
    frame->item[0] = UINT32_MAX;
    frame->parent[0] = UINT32_MAX;
    frame->size[0] = sdk_size(100, 60);
    frame->a11y[0] = (JuiA11y){.node = 0, .role = sdk_role_grid};
    frame->a11y_count = 1;
    frame->a11y_rows.count = rows_shown;
    for (uint32_t row = 0; row < rows_shown; row++) {
        frame->a11y_rows.rows[row] = (JuiA11yRow){.row = row, .role = sdk_role_row, .down = {row + 1, 9}, .size = sdk_size(100, 20)};
    }
}

static uint32_t told_ways(void) {
    uint32_t flags = 0;
    jui_a11y_reset(&mirror);
    uint32_t length = jui_a11y_update(&mirror, &engine);
    if (length == 0) {
        return UINT32_MAX;
    }
    memcpy(&flags, mirror.bytes + (1 + 4) * sizeof flags, sizeof flags);
    return flags & ways;
}

static void a_table_says_where_reading_goes_on(ctest_t *test) {
    table();
    JuiA11yRow *rows = engine.frame.a11y_rows.rows;
    CHECK_EQ_U64(test, told_ways(), 0);
    rows[2].flags = sdk_a11y_hidden;
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_on);
    rows[0].flags = sdk_a11y_hidden;
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_on | sdk_a11y_reads_back);
    rows[2].flags = 0;
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_back);
}

static void a_scroll_says_where_reading_goes_on(ctest_t *test) {
    table();
    engine.frame.a11y_rows.count = 0;
    engine.frame.scroll_count = 1;
    JuiScroll *scroll = &engine.frame.scrolls[0];
    *scroll = (JuiScroll){.node = 0, .rect = {0, sdk_size(100, 60)}, .content = 200, .axis = sdk_axis_vertical};
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_on);
    scroll->offset = 50;
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_on | sdk_a11y_reads_back);
    scroll->offset = 140;
    CHECK_EQ_U64(test, told_ways(), sdk_a11y_reads_back);
}

CTEST_SUITE("reading",
            { "a_table_says_where_reading_goes_on", a_table_says_where_reading_goes_on },
            { "a_scroll_says_where_reading_goes_on", a_scroll_says_where_reading_goes_on })
