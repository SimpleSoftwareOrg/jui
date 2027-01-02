#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
    values_least = 3,
    values_most = 9,
    arcs_most = 64
};

typedef struct {
    uint32_t colours[arcs_most];
    SdkPoint points[arcs_most];
    uint32_t count;
} Arcs;

static JuiEngine engine;

static void pie_with(uint32_t count, uint32_t zeros) {
    static const char *const names[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
    int32_t values[values_most];
    for (uint32_t index = 0; index < count; index++) {
        values[index] = (zeros >> index & 1) != 0 ? 0 : 2;
    }
    chart_screen(&engine, chart_pie_chart);
    chart_numbers(&engine, "/shares", values, count);
    chart_words(&engine, "/names", names, count);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_labels, "/names");
    jui_engine_frame(&engine);
}

static void read_arcs(Arcs *arcs) {
    arcs->count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count && arcs->count < arcs_most; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_arc) {
            arcs->colours[arcs->count] = draw->style;
            arcs->points[arcs->count] = draw->point;
            arcs->count++;
        }
    }
}

static uint32_t drawn_of(uint32_t count, uint32_t zeros) {
    uint32_t drawn = 0;
    for (uint32_t index = 0; index < count; index++) {
        drawn += (zeros >> index & 1) == 0 ? 1 : 0;
    }
    return drawn;
}

static void check_ring(ctest_t *test, const Arcs *arcs, uint32_t drawn) {
    static Arcs full;
    pie_with(drawn, 0);
    read_arcs(&full);
    for (uint32_t order = 0; order < drawn; order++) {
        CHECK_EQ_U64(test, arcs->colours[order], full.colours[order]);
        CHECK(test, drawn == 1 || arcs->colours[order] != arcs->colours[(order + 1) % drawn]);
    }
}

static void check_legend(ctest_t *test, const Arcs *arcs, uint32_t count, uint32_t zeros) {
    uint32_t drawn = drawn_of(count, zeros);
    uint32_t order = 0;
    CHECK_EQ_U64(test, arcs->count, drawn + count);
    for (uint32_t index = 0; index < count; index++) {
        bool zero = (zeros >> index & 1) != 0;
        uint32_t wanted = zero ? jui_host_token(sdk_token_color_text_secondary) : arcs->colours[order];
        CHECK_EQ_U64(test, arcs->colours[drawn + index], wanted);
        order += zero ? 0 : 1;
    }
}

static void check_tips(ctest_t *test, const Arcs *arcs, uint32_t count, uint32_t drawn) {
    static Arcs hovered;
    for (uint32_t index = 0; index < count; index++) {
        SdkPoint entry = arcs->points[drawn + index];
        kit_pointer(&engine, records_pointer_move, sdk_left(entry) / chart_quarter, sdk_top(entry) / chart_quarter);
        jui_engine_frame(&engine);
        read_arcs(&hovered);
        CHECK(test, hovered.count > arcs->count);
        CHECK_EQ_U64(test, hovered.colours[hovered.count - 1], arcs->colours[drawn + index]);
    }
}

static void every_pie(ctest_t *test, uint32_t count) {
    static Arcs arcs;
    for (uint32_t zeros = 0; zeros + 1 < 1u << count; zeros++) {
        uint32_t drawn = drawn_of(count, zeros);
        pie_with(count, zeros);
        read_arcs(&arcs);
        check_legend(test, &arcs, count, zeros);
        check_tips(test, &arcs, count, drawn);
        check_ring(test, &arcs, drawn);
    }
}

static void a_slice_of_zero_takes_no_colour(ctest_t *test) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
    for (uint32_t count = values_least; count <= values_most; count++) {
        every_pie(test, count);
    }
}

static void a_pie_of_zeros_has_no_slice(ctest_t *test) {
    static Arcs arcs;
    pie_with(values_least, (1u << values_least) - 1);
    read_arcs(&arcs);
    check_legend(test, &arcs, values_least, (1u << values_least) - 1);
}

CTEST_SUITE("chart_slices",
            {"a_slice_of_zero_takes_no_colour", a_slice_of_zero_takes_no_colour},
            {"a_pie_of_zeros_has_no_slice", a_pie_of_zeros_has_no_slice})
