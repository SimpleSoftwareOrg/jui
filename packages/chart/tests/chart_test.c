#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/draw/cpu.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/chart.h"
#include "packages/chart/src/parts.h"
#include "render/raster/raster.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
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
static const char *const days[week] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const two_paths[] = {"/revenue", "/costs"};
static const char *const two_labels[] = {"Revenue", "Costs"};

static void weekly(void) {
    static const int32_t revenue[week] = {120000, 132000, 101000, 134000, 290000, 330000, 210000};
    static const int32_t costs[week] = {80000, 82000, 79000, 90000, 150000, 160000, 98000};
    chart_numbers(&engine, "/revenue", revenue, week);
    chart_numbers(&engine, "/costs", costs, week);
    chart_words(&engine, "/days", days, week);
    chart_series_of(&engine, 2, two_paths, two_labels);
}

static void line_area(void) {
    chart_screen(&engine, chart_line_chart);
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
    chart_screen(&engine, chart_bar_chart);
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
    chart_screen(&engine, chart_pie_chart);
    chart_numbers(&engine, "/shares", shares, 5);
    chart_words(&engine, "/names", names, 5);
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
    chart_screen(&engine, chart_scatter_chart);
    chart_numbers(&engine, "/spend", spend, 10);
    chart_numbers(&engine, "/stay", stay, 10);
    chart_series_of(&engine, 1, paths, labels);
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
    chart_screen(&engine, chart_heat_map);
    chart_numbers(&engine, "/cells", cells, week * hours);
    chart_words(&engine, "/days", days, week);
    chart_words(&engine, "/hours", marks, hours);
    kit_slot_bound(&engine, slot_chart, chart_heat_map_values, "/cells");
    kit_slot_number(&engine, slot_chart, chart_heat_map_columns, hours);
    kit_slot_bound(&engine, slot_chart, chart_heat_map_row_labels, "/days");
    kit_slot_bound(&engine, slot_chart, chart_heat_map_column_labels, "/hours");
    jui_engine_frame(&engine);
}

static void kpi(void) {
    static const int32_t trend[] = {310, 290, 350, 420, 380, 460, 510, 480, 560, 610};
    chart_screen(&engine, chart_kpi);
    chart_numbers(&engine, "/trend", trend, 10);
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
    {"line_area", line_area, 0xa3256c4effdcd2a1u, 0x0d495124455112d5u},
    {"line_tooltip", line_tooltip, 0xbf9e31a78bc966f2u, 0x6cc6de1ced922fc1u},
    {"bars_grouped", bars_grouped, 0x6f2e05573721ad5du, 0xb5d1ec4e224af6ecu},
    {"bars_stacked", bars_stacked, 0x7a046e65c166e411u, 0x244bddcb6514f567u},
    {"pie", pie_plain, 0x3c35281daf0db502u, 0x9161fa8f3e4b9a5bu},
    {"donut", pie_donut, 0xf3bf419a7365472cu, 0x125e4d05ce988ef6u},
    {"scatter", scatter, 0x6c9ffc8d7cdd26b9u, 0x7baef4bf42d7b7ffu},
    {"heat", heat, 0xd40f476405f917b2u, 0xa6c4a8edcaeed00bu},
    {"kpi", kpi, 0x6901fa9040a8330au, 0xdef0efeae76cd4f5u},
};

static void every_chart_matches_its_golden(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof goldens / sizeof goldens[0]; index++) {
        const Golden *golden = &goldens[index];
        (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
        golden->build();
        CHECK_EQ_U64(test, engine.frame.refused, 0);
        uint64_t ant = picture(golden->name, "ant") ^ jui_frame_digest(&engine.frame);
        (void)jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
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
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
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

typedef struct {
    int32_t choice;
    int32_t hue;
} NamedColour;

static int32_t channel_of(uint32_t colour, uint32_t shift) {
    return (int32_t)(colour >> shift & 255);
}

static int32_t hue_of(uint32_t colour) {
    int32_t red = channel_of(colour, 24);
    int32_t green = channel_of(colour, 16);
    int32_t blue = channel_of(colour, 8);
    int32_t top = red > green ? red : green;
    int32_t low = red < green ? red : green;
    top = top > blue ? top : blue;
    low = low < blue ? low : blue;
    if (top == low) {
        return -360;
    }
    int32_t part = top == red ? green - blue : (top == green ? blue - red : red - green);
    int32_t start = top == red ? 360 : (top == green ? 120 : 240);
    return (start + part * 60 / (top - low)) % 360;
}

static bool near_hue(uint32_t colour, int32_t hue) {
    int32_t turn = (hue_of(colour) - hue + 720) % 360;
    return turn <= 9 || turn >= 351;
}

static uint32_t drawn_in(uint32_t kind, int32_t hue) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        found += draw->kind == kind && near_hue(draw->style, hue) ? 1 : 0;
    }
    return found;
}

static void check_named_colours(ctest_t *test) {
    static const NamedColour named[] = {
        {chart_series_color_blue, 212}, {chart_series_color_green, 129}, {chart_series_color_gold, 41}, {chart_series_color_red, 0},
        {chart_series_color_cyan, 168}, {chart_series_color_purple, 251}, {chart_series_color_magenta, 335}, {chart_series_color_orange, 21}};
    for (uint32_t index = 0; index < sizeof named / sizeof named[0]; index++) {
        bars_grouped();
        kit_slot_number(&engine, slot_first_series, chart_series_color, named[index].choice);
        kit_slot_number(&engine, slot_first_series + 1, chart_series_color, named[index].choice);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, drawn_in(jui_draw_fill, named[index].hue), week * 2);
    }
}

static void a_named_colour_is_that_colour(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
            (void)jui_host_theme(theme, mode, JUI_THEME_DENSITY_COMFORTABLE);
            check_named_colours(test);
        }
    }
}

static void a_figure_rises_in_green_and_falls_in_red(ctest_t *test) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kpi();
    CHECK_EQ_U64(test, drawn_in(jui_draw_fill, 129), 1);
    kit_slot_number(&engine, slot_chart, chart_kpi_delta, -125);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, drawn_in(jui_draw_fill, 129), 0);
    CHECK_EQ_U64(test, drawn_in(jui_draw_fill, 0), 1);
}

static const char *const rings[] = {
    "12",
    "123",
    "1234",
    "12345",
    "123456",
    "1234578",
    "12345678",
    "123456783",
    "1234567812",
    "123456781234578",
    "12345678123456783"};

static void pie_of(uint32_t count) {
    static const int32_t shares[] = {3, 2, 2, 2, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
    static const char *const names[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17"};
    chart_screen(&engine, chart_pie_chart);
    chart_numbers(&engine, "/shares", shares, count);
    chart_words(&engine, "/names", names, count);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_labels, "/names");
    jui_engine_frame(&engine);
}

static uint32_t ring_colour(const char *ring, uint32_t order) {
    return jui_host_token(sdk_token_color_chart_1 + (uint32_t)(ring[order] - '1'));
}

static uint32_t last_arc_colour(void) {
    uint32_t colour = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        colour = engine.frame.draws[index].kind == jui_draw_arc ? engine.frame.draws[index].style : colour;
    }
    return colour;
}

static uint32_t check_ring(ctest_t *test, const char *ring) {
    uint32_t count = (uint32_t)strlen(ring);
    uint32_t arcs = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_arc) {
            CHECK_EQ_U64(test, draw->style, ring_colour(ring, arcs % count));
            arcs++;
        }
    }
    return arcs;
}

static void a_pie_closes_with_colours_that_stay_apart(ctest_t *test) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
    for (uint32_t index = 0; index < sizeof rings / sizeof rings[0]; index++) {
        uint32_t count = (uint32_t)strlen(rings[index]);
        pie_of(count);
        uint32_t arcs = check_ring(test, rings[index]);
        CHECK(test, count > chart_palette_size ? arcs > count : arcs == count * 2);
        (void)hovered_frame(90, 30);
        CHECK_EQ_U64(test, marked_colour(), ring_colour(rings[index], count - 1));
        CHECK_EQ_U64(test, last_arc_colour(), ring_colour(rings[index], count - 1));
    }
}

static JuiBytes chart_value(void) {
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        const JuiA11y *entry = &engine.frame.a11y[index];
        if (entry->value_length > 0) {
            return (JuiBytes){engine.frame.text + entry->value_offset, entry->value_length};
        }
    }
    return (JuiBytes){0};
}

static void a_share_that_does_not_fit_is_left_out_whole(ctest_t *test) {
    static int32_t shares[64];
    for (uint32_t index = 0; index < 64; index++) {
        shares[index] = index < 2 || index == 63 ? 100 : 1;
    }
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    chart_screen(&engine, chart_pie_chart);
    chart_numbers(&engine, "/shares", shares, 64);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    jui_engine_frame(&engine);
    JuiBytes value = chart_value();
    CHECK_EQ_U64(test, value.length, 254);
    CHECK(test, value.length >= 10 && memcmp(value.bytes, "27%, 27%, ", 10) == 0);
    CHECK(test, value.length >= 6 && memcmp(value.bytes + value.length - 6, ", 0%, ", 6) == 0);
}

CTEST_SUITE("chart",
            {"every_chart_matches_its_golden", every_chart_matches_its_golden},
            {"the_hint_changes_only_with_the_category", the_hint_changes_only_with_the_category},
            {"a_press_released_outside_pins_nothing", a_press_released_outside_pins_nothing},
            {"the_slice_under_a_point_is_the_drawn_one", the_slice_under_a_point_is_the_drawn_one},
            {"the_hole_and_the_corner_pick_nothing", the_hole_and_the_corner_pick_nothing},
            {"a_named_colour_is_that_colour", a_named_colour_is_that_colour},
            {"a_figure_rises_in_green_and_falls_in_red", a_figure_rises_in_green_and_falls_in_red},
            {"a_pie_closes_with_colours_that_stay_apart", a_pie_closes_with_colours_that_stay_apart},
            {"a_share_that_does_not_fit_is_left_out_whole", a_share_that_does_not_fit_is_left_out_whole})
