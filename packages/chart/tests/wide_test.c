#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
    text_room = 64
};

typedef struct {
    double low;
    double high;
    double step;
    uint32_t bottom;
    uint32_t top;
    uint32_t left;
    uint32_t width;
} Axis;

static JuiEngine engine;
static const double quarters = chart_quarter;
static const char *const paths[] = {"/first", "/second"};
static const char *const unnamed[] = {"", ""};
static const double sizes[] = {
    1, 12345, 1073741823, 1073741824, 2147483647, 2147483648, 3000000000, 1000000000000000, 9007199254740991,
    -1, -1073741824, -2147483648, -3000000000, -1000000000000000, -9007199254740991};

static void numbers(const char *path, const double *values, uint32_t count) {
    char item[text_room];
    kit_data_container(&engine, path, records_value_array);
    for (uint32_t index = 0; index < count; index++) {
        snprintf(item, sizeof item, "%s/%u", path, index);
        kit_data_number(&engine, item, values[index]);
    }
}

static void copied(const JuiDraw *draw, char *text) {
    uint32_t length = draw->text_length < text_room - 1 ? draw->text_length : text_room - 1;
    memcpy(text, engine.frame.text + draw->text_offset, length);
    text[length] = 0;
}

static double read_number(const JuiDraw *draw) {
    char text[text_room];
    char *unit = NULL;
    copied(draw, text);
    double number = strtod(text, &unit);
    double factor = *unit == 'k' ? 1e3 : (*unit == 'M' ? 1e6 : (*unit == 'G' ? 1e9 : (*unit == 'T' ? 1e12 : 1)));
    return number * factor;
}

static bool is_line(const JuiDraw *draw) {
    return draw->kind == jui_draw_rect && draw->style == sdk_box_divider;
}

static Axis value_axis(void) {
    Axis axis = {0, 0, 1, 0, 0, 0, 0};
    uint32_t lines = 0;
    for (uint32_t index = 0; index + 1 < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (is_line(draw)) {
            axis.high = read_number(draw + 1);
            axis.top = sdk_top(draw->point);
            axis.low = lines == 0 ? axis.high : axis.low;
            axis.bottom = lines == 0 ? axis.top : axis.bottom;
            axis.left = sdk_left(draw->point);
            axis.width = sdk_width(draw->size);
            lines++;
        }
    }
    axis.step = lines > 1 ? (axis.high - axis.low) / (lines - 1) : 1;
    return axis;
}

static double read_height(const Axis *axis, SdkPoint point) {
    double share = (axis->bottom - (double)sdk_top(point) / quarters) / (axis->bottom - axis->top);
    return axis->low + share * (axis->high - axis->low);
}

static bool within(double read, double sent, double step) {
    double apart = read > sent ? read - sent : sent - read;
    return apart * 4 <= step;
}

static const JuiDraw *nth_draw(uint32_t kind, uint32_t wanted) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        if (engine.frame.draws[index].kind == kind && found++ == wanted) {
            return &engine.frame.draws[index];
        }
    }
    return NULL;
}

static SdkPoint bar_end(uint32_t order, bool falls) {
    const JuiDraw *bar = nth_draw(jui_draw_fill, order);
    if (bar == NULL) {
        return 0;
    }
    return engine.frame.points[bar->text_offset + (falls ? 1 : 0)];
}

static bool read_aloud(const char *wanted) {
    static char text[text_room * 8];
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        const JuiA11y *entry = &engine.frame.a11y[index];
        uint32_t length = entry->value_length < sizeof text - 1 ? entry->value_length : (uint32_t)sizeof text - 1;
        memcpy(text, engine.frame.text + entry->value_offset, length);
        text[length] = 0;
        if (strstr(text, wanted) != NULL) {
            return true;
        }
    }
    return false;
}

static bool written(const char *wanted) {
    char text[text_room];
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        if (engine.frame.draws[index].kind == jui_draw_text) {
            copied(&engine.frame.draws[index], text);
            if (strcmp(text, wanted) == 0) {
                return true;
            }
        }
    }
    return false;
}

static void chart_with(uint32_t kind, double value) {
    const double values[] = {value, value / 4, -value / 2};
    chart_screen(&engine, kind);
    numbers("/first", values, 3);
    chart_series_of(&engine, 1, paths, unnamed);
    if (kind == chart_scatter_chart) {
        kit_slot_bound(&engine, slot_first_series, chart_series_x, "/first");
    }
    jui_engine_frame(&engine);
}

static void check_figure(ctest_t *test, double value) {
    char figure[text_room];
    snprintf(figure, sizeof figure, "%.0f", value);
    CHECK(test, read_aloud(figure));
    Axis axis = value_axis();
    kit_click(&engine, axis.left + 1, axis.bottom - 1);
    jui_engine_frame(&engine);
    CHECK(test, written(figure));
    CHECK(test, read_aloud(figure));
}

static void a_bar_ends_beside_the_label_of_its_size(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof sizes / sizeof sizes[0]; index++) {
        chart_with(chart_bar_chart, sizes[index]);
        Axis axis = value_axis();
        CHECK(test, within(read_height(&axis, bar_end(0, sizes[index] < 0)), sizes[index], axis.step));
        check_figure(test, sizes[index]);
    }
}

static void a_line_passes_beside_the_label_of_its_size(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof sizes / sizeof sizes[0]; index++) {
        chart_with(chart_line_chart, sizes[index]);
        Axis axis = value_axis();
        const JuiDraw *line = nth_draw(jui_draw_stroke, 0);
        CHECK(test, line != NULL && within(read_height(&axis, engine.frame.points[line->text_offset]), sizes[index], axis.step));
        check_figure(test, sizes[index]);
    }
}

static double read_across(const Axis *axis, SdkPoint point) {
    const JuiDraw *first = NULL;
    const JuiDraw *last = NULL;
    for (uint32_t index = 1; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_text && !is_line(draw - 1)) {
            first = first == NULL ? draw : first;
            last = draw;
        }
    }
    if (first == NULL) {
        return 0;
    }
    double share = ((double)sdk_left(point) / quarters - axis->left) / axis->width;
    return read_number(first) + share * (read_number(last) - read_number(first));
}

static void a_dot_stands_beside_both_labels_of_its_size(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof sizes / sizeof sizes[0]; index++) {
        chart_with(chart_scatter_chart, sizes[index]);
        Axis axis = value_axis();
        const JuiDraw *dot = nth_draw(jui_draw_arc, 0);
        CHECK(test, dot != NULL && within(read_height(&axis, dot->point), sizes[index], axis.step));
        CHECK(test, dot != NULL && within(read_across(&axis, dot->point), sizes[index], axis.step));
    }
}

static void stacked_bars_add_up_beside_the_axis(ctest_t *test) {
    static const double shares[] = {3000000000, 1000};
    chart_screen(&engine, chart_bar_chart);
    numbers("/first", shares, 2);
    numbers("/second", shares, 2);
    chart_series_of(&engine, 2, paths, unnamed);
    kit_slot_number(&engine, slot_chart, chart_bar_chart_stacked, 1);
    jui_engine_frame(&engine);
    Axis axis = value_axis();
    CHECK(test, within(read_height(&axis, bar_end(0, false)), 3000000000, axis.step));
    CHECK(test, within(read_height(&axis, bar_end(1, false)), 6000000000, axis.step));
}

static void the_ends_an_agent_asks_for_are_kept(ctest_t *test) {
    chart_with(chart_line_chart, 5);
    kit_slot_number(&engine, slot_chart, chart_line_chart_min, -4000000000);
    kit_slot_number(&engine, slot_chart, chart_line_chart_max, 4000000000);
    jui_engine_frame(&engine);
    Axis axis = value_axis();
    CHECK(test, axis.low == -4000000000 && axis.high == 4000000000);
    chart_with(chart_bar_chart, 5);
    kit_slot_number(&engine, slot_chart, chart_bar_chart_max, 4000000000);
    jui_engine_frame(&engine);
    axis = value_axis();
    CHECK(test, axis.high == 4000000000);
}

static void a_pie_shares_and_adds_large_values(ctest_t *test) {
    static const double shares[] = {6000000000000000, 3000000000000000, 1000000000000000};
    chart_screen(&engine, chart_pie_chart);
    numbers("/first", shares, 3);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/first");
    kit_slot_number(&engine, slot_chart, chart_pie_chart_donut, 1);
    jui_engine_frame(&engine);
    CHECK(test, read_aloud("60%, 30%, 10%"));
    CHECK(test, written("10000T"));
    const JuiDraw *slice = nth_draw(jui_draw_arc, 0);
    CHECK(test, slice != NULL && sdk_height(slice->text_offset) == sdk_turn_whole * 3 / 5);
}

static void a_heat_map_shades_large_values_apart(ctest_t *test) {
    static const double cells[] = {2000000000, 4000000000, 6000000000};
    chart_screen(&engine, chart_heat_map);
    numbers("/first", cells, 3);
    kit_slot_bound(&engine, slot_chart, chart_heat_map_values, "/first");
    kit_slot_number(&engine, slot_chart, chart_heat_map_columns, 3);
    jui_engine_frame(&engine);
    const JuiDraw *cell = nth_draw(jui_draw_fill, 0);
    CHECK(test, cell != NULL && cell[0].style != cell[1].style && cell[1].style != cell[2].style);
}

static void a_trend_of_large_values_rises_evenly(ctest_t *test) {
    static const double trend[] = {2000000000, 4000000000, 6000000000};
    chart_screen(&engine, chart_kpi);
    numbers("/first", trend, 3);
    kit_slot_bound(&engine, slot_chart, chart_kpi_trend, "/first");
    jui_engine_frame(&engine);
    const JuiDraw *line = nth_draw(jui_draw_stroke, 0);
    const SdkPoint *point = engine.frame.points + (line != NULL ? line->text_offset : 0);
    uint32_t lower = sdk_top(point[0]) - sdk_top(point[1]);
    uint32_t upper = sdk_top(point[1]) - sdk_top(point[2]);
    CHECK(test, line != NULL && lower > 0 && lower <= upper + chart_quarter && upper <= lower + chart_quarter);
}

CTEST_SUITE("chart_wide",
            {"a_bar_ends_beside_the_label_of_its_size", a_bar_ends_beside_the_label_of_its_size},
            {"a_line_passes_beside_the_label_of_its_size", a_line_passes_beside_the_label_of_its_size},
            {"a_dot_stands_beside_both_labels_of_its_size", a_dot_stands_beside_both_labels_of_its_size},
            {"stacked_bars_add_up_beside_the_axis", stacked_bars_add_up_beside_the_axis},
            {"the_ends_an_agent_asks_for_are_kept", the_ends_an_agent_asks_for_are_kept},
            {"a_pie_shares_and_adds_large_values", a_pie_shares_and_adds_large_values},
            {"a_heat_map_shades_large_values_apart", a_heat_map_shades_large_values_apart},
            {"a_trend_of_large_values_rises_evenly", a_trend_of_large_values_rises_evenly})
