#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/draw/cpu.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/chart.h"
#include "packages/chart/src/catalog.h"
#include "render/raster/raster.h"
#include "theme/theme_axes.h"

enum {
    slot_root,
    slot_chart,
    slot_first_series,
    chart_slot = 1,
    view_width = 480,
    view_height = 260,
    week = 7,
    hours = 24
};

typedef void (*Builder)(void);

typedef struct {
    const char *name;
    Builder build;
    uint64_t ant;
    uint64_t material;
} Golden;

static JuiEngine engine;
static JuiDrawing drawing;
static bool opened;
static uint8_t frame[(size_t)view_height * view_width * raster_pixel_bytes];
static const char chart_id[] = "io.github.simplesoftwareorg.jui.chart.v1";

static void numbers(const char *path, const int32_t *values, uint32_t count) {
    char item[64];
    kit_data_container(&engine, path, records_value_array);
    for (uint32_t index = 0; index < count; index++) {
        snprintf(item, sizeof item, "%s/%u", path, index);
        kit_data_number(&engine, item, values[index]);
    }
}

static void words(const char *path, const char *const *values, uint32_t count) {
    char item[64];
    kit_data_container(&engine, path, records_value_array);
    for (uint32_t index = 0; index < count; index++) {
        snprintf(item, sizeof item, "%s/%u", path, index);
        kit_data_text(&engine, item, values[index]);
    }
}

static void screen(uint32_t kind) {
    static const uint32_t root[] = {slot_chart};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, chart_slot, chart_id, chart_catalog_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_chart, chart_slot, kind);
    jui_engine_register(&engine, chart_package());
}

static void series(uint32_t count, const char *const *paths, const char *const *labels) {
    uint32_t children[4];
    for (uint32_t index = 0; index < count; index++) {
        children[index] = slot_first_series + index;
        kit_typed(&engine, children[index], chart_slot, chart_series);
        kit_slot_bound(&engine, children[index], chart_series_values, paths[index]);
        kit_slot_text(&engine, children[index], chart_series_label, labels[index]);
    }
    kit_children(&engine, slot_chart, children, count);
}

static const char *const days[week] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const two_paths[] = {"/revenue", "/costs"};
static const char *const two_labels[] = {"Revenue", "Costs"};

static void weekly(void) {
    static const int32_t revenue[week] = {120000, 132000, 101000, 134000, 290000, 330000, 210000};
    static const int32_t costs[week] = {80000, 82000, 79000, 90000, 150000, 160000, 98000};
    numbers("/revenue", revenue, week);
    numbers("/costs", costs, week);
    words("/days", days, week);
    series(2, two_paths, two_labels);
}

static void line_area(void) {
    screen(chart_line_chart);
    weekly();
    kit_slot_bound(&engine, slot_chart, chart_line_chart_labels, "/days");
    kit_slot_number(&engine, slot_chart, chart_line_chart_area, 1);
    kit_slot_number(&engine, slot_chart, chart_line_chart_decimals, 2);
    jui_engine_frame(&engine);
}

static void line_tooltip(void) {
    line_area();
    kit_click(&engine, 300, 120);
    jui_engine_frame(&engine);
}

static void bars_grouped(void) {
    screen(chart_bar_chart);
    weekly();
    kit_slot_bound(&engine, slot_chart, chart_bar_chart_labels, "/days");
    kit_slot_number(&engine, slot_chart, chart_bar_chart_decimals, 2);
    jui_engine_frame(&engine);
}

static void bars_stacked(void) {
    bars_grouped();
    kit_slot_number(&engine, slot_chart, chart_bar_chart_stacked, 1);
    jui_engine_frame(&engine);
}

static void pie(bool donut) {
    static const int32_t shares[] = {4200, 2600, 1800, 900, 500};
    static const char *const names[] = {"Bar", "Kitchen", "Tickets", "Cloakroom", "Other"};
    screen(chart_pie_chart);
    numbers("/shares", shares, 5);
    words("/names", names, 5);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_labels, "/names");
    kit_slot_number(&engine, slot_chart, chart_pie_chart_donut, donut ? 1 : 0);
    jui_engine_frame(&engine);
}

static void pie_plain(void) {
    pie(false);
}

static void pie_donut(void) {
    pie(true);
}

static void scatter(void) {
    static const int32_t spend[] = {12, 25, 31, 44, 52, 61, 70, 18, 39, 88};
    static const int32_t stay[] = {40, 55, 62, 80, 95, 101, 130, 45, 70, 150};
    static const char *const paths[] = {"/stay"};
    static const char *const labels[] = {"Guests"};
    screen(chart_scatter_chart);
    numbers("/spend", spend, 10);
    numbers("/stay", stay, 10);
    series(1, paths, labels);
    kit_slot_bound(&engine, slot_first_series, chart_series_x, "/spend");
    jui_engine_frame(&engine);
}

static void heat(void) {
    static int32_t cells[week * hours];
    for (uint32_t index = 0; index < week * hours; index++) {
        uint32_t hour = index % hours;
        cells[index] = (int32_t)((hour >= 20 || hour < 3 ? 60 : 5) + (index / hours) * 9 + hour % 5);
    }
    static const char *const marks[hours] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11",
                                             "12", "13", "14", "15", "16", "17", "18", "19", "20", "21", "22", "23"};
    screen(chart_heat_map);
    numbers("/cells", cells, week * hours);
    words("/days", days, week);
    words("/hours", marks, hours);
    kit_slot_bound(&engine, slot_chart, chart_heat_map_values, "/cells");
    kit_slot_number(&engine, slot_chart, chart_heat_map_columns, hours);
    kit_slot_bound(&engine, slot_chart, chart_heat_map_row_labels, "/days");
    kit_slot_bound(&engine, slot_chart, chart_heat_map_column_labels, "/hours");
    jui_engine_frame(&engine);
}

static void kpi(void) {
    static const int32_t trend[] = {310, 290, 350, 420, 380, 460, 510, 480, 560, 610};
    screen(chart_kpi);
    numbers("/trend", trend, 10);
    kit_slot_number(&engine, slot_chart, chart_kpi_value, 1234567);
    kit_slot_text(&engine, slot_chart, chart_kpi_label, "Revenue this week");
    kit_slot_number(&engine, slot_chart, chart_kpi_decimals, 2);
    kit_slot_number(&engine, slot_chart, chart_kpi_delta, 125);
    kit_slot_bound(&engine, slot_chart, chart_kpi_trend, "/trend");
    jui_engine_frame(&engine);
}

static uint64_t mix(uint64_t hash, const uint8_t *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        hash = (hash ^ bytes[index]) * 1099511628211u;
    }
    return hash;
}

static FILE *open_picture(const char *name, const char *theme) {
    const char *folder = getenv("CHART_PICTURES");
    char path[256];
    if (folder == NULL) {
        return NULL;
    }
    snprintf(path, sizeof path, "%s/%s-%s.ppm", folder, name, theme);
    FILE *file = fopen(path, "wb");
    if (file != NULL) {
        fprintf(file, "P6\n%u %u\n255\n", view_width, view_height);
    }
    return file;
}

static void write_rows(FILE *file, uint32_t count) {
    for (uint32_t pixel = 0; file != NULL && pixel < count * view_width; pixel++) {
        fwrite(frame + (size_t)pixel * raster_pixel_bytes, 1, 3, file);
    }
}

static uint64_t picture(const char *name, const char *theme) {
    opened = opened || jui_draw_cpu_open(&drawing);
    if (!opened || !jui_draw_cpu_settle(&drawing, &engine)) {
        return 0;
    }
    struct raster_rows rows = {frame, view_width, 0, view_height};
    if (!jui_draw_cpu_raster(&drawing, &engine, &rows)) {
        return 0;
    }
    FILE *file = open_picture(name, theme);
    uint64_t hash = mix(14695981039346656037u, frame, sizeof frame);
    write_rows(file, view_height);
    if (file != NULL) {
        fclose(file);
    }
    return hash;
}

static const Golden goldens[] = {
    {"line_area", line_area, 0xde3e2b0ec7fe144eu, 0x02e203895f9ac869u},
    {"line_tooltip", line_tooltip, 0xc8ed40aab1f7975fu, 0xd2419046a4f84c20u},
    {"bars_grouped", bars_grouped, 0x167eab2853de4a5fu, 0x15e8ecaee63bf5beu},
    {"bars_stacked", bars_stacked, 0x0089a7ffd73bed4cu, 0xa6718f2b7055c993u},
    {"pie", pie_plain, 0x37bc668b9f8baf7bu, 0xf494a5e2bcca9b08u},
    {"donut", pie_donut, 0x7d5426911308d376u, 0x8bf56e019441839du},
    {"scatter", scatter, 0x41d938b18b997989u, 0x930bb5e742ceb92fu},
    {"heat", heat, 0x6ae3e5d68cf97b68u, 0x2ae8163513d88c81u},
    {"kpi", kpi, 0x7ab8b6850bb5a0e2u, 0xc986db799aa36870u},
};

static void every_chart_matches_its_golden(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof goldens / sizeof goldens[0]; index++) {
        const Golden *golden = &goldens[index];
        jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
        golden->build();
        CHECK_EQ_U64(test, engine.frame.refused, 0);
        uint64_t ant = picture(golden->name, "ant") ^ jui_frame_digest(&engine.frame);
        jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
        golden->build();
        uint64_t material = picture(golden->name, "material") ^ jui_frame_digest(&engine.frame);
        if (getenv("CHART_PRINT") != NULL) {
            printf("    {\"%s\", 0x%016llxu, 0x%016llxu}, points %u\n", golden->name, (unsigned long long)ant,
                   (unsigned long long)material, engine.frame.point_count);
        }
        CHECK_EQ_U64(test, ant, golden->ant);
        CHECK_EQ_U64(test, material, golden->material);
    }
}

static uint64_t hovered_frame(uint32_t left, uint32_t top) {
    kit_pointer(&engine, records_pointer_move, left, top);
    jui_engine_frame(&engine);
    return jui_frame_digest(&engine.frame);
}

static void check_bands(ctest_t *test, Builder build) {
    build();
    uint64_t rest = jui_frame_digest(&engine.frame);
    uint64_t first = hovered_frame(300, 120);
    CHECK(test, first != rest);
    CHECK_EQ_U64(test, hovered_frame(310, 160), first);
    CHECK(test, hovered_frame(370, 120) != first);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_digest(&engine.frame), rest);
}

static void the_hint_changes_only_with_the_category(ctest_t *test) {
    check_bands(test, line_area);
    check_bands(test, bars_grouped);
    check_bands(test, bars_stacked);
}

static void a_press_released_outside_pins_nothing(ctest_t *test) {
    line_area();
    uint64_t rest = jui_frame_digest(&engine.frame);
    kit_pointer(&engine, records_pointer_down, 300, 120);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_digest(&engine.frame), rest);
    kit_pointer(&engine, records_pointer_up, 300, 255);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_digest(&engine.frame), rest);
    kit_click(&engine, 300, 120);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_digest(&engine.frame) != rest);
    kit_click(&engine, 300, 120);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_digest(&engine.frame), rest);
}

static uint32_t pixel_at(uint32_t left, uint32_t top) {
    const uint8_t *bytes = frame + ((size_t)top * view_width + left) * raster_pixel_bytes;
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

static uint32_t marked_colour(void) {
    uint32_t colour = 0;
    for (uint32_t index = 1; index < engine.frame.draw_count; index++) {
        bool gap = engine.frame.draws[index - 1].kind == jui_draw_stroke;
        colour = gap && engine.frame.draws[index].kind == jui_draw_arc ? engine.frame.draws[index].style : colour;
    }
    return colour;
}

static bool slice_colour(uint32_t colour) {
    for (uint32_t order = 0; order < 5; order++) {
        if (colour == jui_host_token(sdk_token_color_chart_1 + order)) {
            return true;
        }
    }
    return false;
}

static uint32_t check_side(ctest_t *test, const double *border, double radius, double side) {
    double across = border[0];
    double down = border[1];
    uint32_t left = (uint32_t)(100 + across * radius - down * side);
    uint32_t top = (uint32_t)(100 + down * radius + across * side);
    uint32_t drawn = pixel_at(left, top);
    if (!slice_colour(drawn)) {
        return 0;
    }
    (void)hovered_frame(left, top);
    CHECK_EQ_U64(test, marked_colour(), drawn);
    return 1;
}

static void check_borders(ctest_t *test, Builder build, uint32_t nearest) {
    static const double borders[][2] = {
        {0.000000, -1.000000},
        {0.481754, 0.876307},
        {-0.904827, 0.425779},
        {-0.770513, -0.637424},
        {-0.309017, -0.951057}};
    uint32_t checked = 0;
    build();
    CHECK(test, picture("borders", "ant") != 0);
    for (uint32_t index = 0; index < 5; index++) {
        for (uint32_t radius = nearest; radius < 99; radius += 4) {
            checked += check_side(test, borders[index], radius, 1.0);
            checked += check_side(test, borders[index], radius, -1.0);
        }
    }
    CHECK(test, checked > (99 - nearest) / 4 * 8);
}

static void the_slice_under_a_point_is_the_drawn_one(ctest_t *test) {
    jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    check_borders(test, pie_plain, 12);
    check_borders(test, pie_donut, 64);
}

static void the_hole_and_the_corner_pick_nothing(ctest_t *test) {
    pie_donut();
    uint64_t rest = jui_frame_digest(&engine.frame);
    CHECK_EQ_U64(test, hovered_frame(100, 60), rest);
    CHECK_EQ_U64(test, hovered_frame(3, 3), rest);
    CHECK(test, hovered_frame(120, 20) != rest);
    CHECK_EQ_U64(test, hovered_frame(400, 5), rest);
}

CTEST_SUITE("chart",
            {"every_chart_matches_its_golden", every_chart_matches_its_golden},
            {"the_hint_changes_only_with_the_category", the_hint_changes_only_with_the_category},
            {"a_press_released_outside_pins_nothing", a_press_released_outside_pins_nothing},
            {"the_slice_under_a_point_is_the_drawn_one", the_slice_under_a_point_is_the_drawn_one},
            {"the_hole_and_the_corner_pick_nothing", the_hole_and_the_corner_pick_nothing})
