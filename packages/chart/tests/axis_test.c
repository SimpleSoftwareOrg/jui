#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

static JuiEngine engine;
static uint32_t swept;
static uint32_t clear_sizes;
static uint32_t overhang;

static bool apart(const JuiDraw *one, const JuiDraw *two, uint32_t font) {
    uint32_t gap = (sdk_height(one->size) - font) / 2;
    uint32_t top = sdk_top(one->point) + gap;
    uint32_t other = sdk_top(two->point) + gap;
    bool beside = sdk_left(one->point) + sdk_width(one->size) <= sdk_left(two->point) || sdk_left(two->point) + sdk_width(two->size) <= sdk_left(one->point);
    return beside || top + font <= other || other + font <= top;
}

static bool below_plot_inside(const JuiDraw *text) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *line = &engine.frame.draws[index];
        if (line->kind == jui_draw_rect && line->style == sdk_box_divider) {
            return sdk_top(text->point) <= sdk_top(line->point) || sdk_left(text->point) + overhang >= sdk_left(line->point);
        }
    }
    return false;
}

static bool labels_clear(uint32_t width, uint32_t font) {
    const JuiFrame *shown = &engine.frame;
    for (uint32_t index = 0; index < shown->draw_count; index++) {
        const JuiDraw *text = &shown->draws[index];
        if (text->kind != jui_draw_text) {
            continue;
        }
        if (sdk_left(text->point) + sdk_width(text->size) > width || !below_plot_inside(text)) {
            return false;
        }
        for (uint32_t other = index + 1; other < shown->draw_count; other++) {
            if (shown->draws[other].kind == jui_draw_text && !apart(text, &shown->draws[other], font)) {
                return false;
            }
        }
    }
    return true;
}

static uint32_t value_labels(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        count += draw->kind == jui_draw_rect && draw->style == sdk_box_divider ? 1 : 0;
    }
    return count;
}

static void sweep(uint32_t height_slot) {
    uint32_t font = jui_host_token(sdk_token_font_size_caption);
    for (uint32_t height = 90; height <= 250; height += 20) {
        kit_slot_number(&engine, slot_chart, height_slot, (int32_t)height);
        for (uint32_t width = 120; width <= view_width; width += 12) {
            kit_viewport(&engine, width, view_height);
            jui_engine_frame(&engine);
            clear_sizes += labels_clear(width, font) && value_labels() >= 2 ? 1 : 0;
            swept++;
        }
    }
}

static void months(uint32_t kind, uint32_t labels, uint32_t height_slot) {
    static const char *const names[] = {"January", "February", "March", "April", "May", "June",
                                        "July", "August", "September", "October", "November", "December"};
    static const int32_t plan[] = {3, 5, 4, 2, 1, 5, 3, 4, 2, 5, 4, 3};
    static const char *const paths[] = {"/plan"};
    static const char *const titles[] = {"Plan"};
    jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    for (uint32_t count = 2; count <= 12; count++) {
        chart_screen(&engine, kind);
        chart_numbers(&engine, "/plan", plan, count);
        chart_words(&engine, "/months", names, count);
        chart_series_of(&engine, 1, paths, titles);
        kit_slot_bound(&engine, slot_chart, labels, "/months");
        sweep(height_slot);
    }
}

static void wide_numbers(int32_t farthest) {
    int32_t spend[] = {0, farthest / 3, farthest};
    static const int32_t plan[] = {3, 5, 4};
    static const char *const paths[] = {"/plan"};
    static const char *const titles[] = {"Guests"};
    chart_screen(&engine, chart_scatter_chart);
    chart_numbers(&engine, "/plan", plan, 3);
    chart_numbers(&engine, "/spend", spend, 3);
    chart_series_of(&engine, 1, paths, titles);
    kit_slot_bound(&engine, slot_first_series, chart_series_x, "/spend");
    kit_slot_number(&engine, slot_chart, chart_scatter_chart_decimals, 2);
    sweep(chart_scatter_chart_height);
}

static void the_numbers_along_the_bottom_are_clear(ctest_t *test) {
    swept = 0;
    clear_sizes = 0;
    overhang = 6;
    wide_numbers(999900);
    wide_numbers(-999900);
    wide_numbers(1200000);
    wide_numbers(70);
    CHECK_EQ_U64(test, clear_sizes, swept);
    CHECK(test, swept > 1000);
}

static void the_axis_labels_are_clear_at_every_size(ctest_t *test) {
    swept = 0;
    clear_sizes = 0;
    overhang = 0;
    months(chart_line_chart, chart_line_chart_labels, chart_line_chart_height);
    months(chart_bar_chart, chart_bar_chart_labels, chart_bar_chart_height);
    CHECK_EQ_U64(test, clear_sizes, swept);
    CHECK(test, swept > 6000);
    CHECK_EQ_U64(test, value_labels(), 6);
}

static void fewer_ticks_keep_both_ends(ctest_t *test) {
    CHECK_EQ_U64(test, chart_tick_stride(6, 100, 20), 1);
    CHECK_EQ_U64(test, chart_tick_stride(6, 99, 20), 5);
    CHECK_EQ_U64(test, chart_tick_stride(5, 60, 20), 2);
    CHECK_EQ_U64(test, chart_tick_stride(7, 45, 20), 3);
    CHECK_EQ_U64(test, chart_tick_stride(7, 19, 20), 7);
    CHECK_EQ_U64(test, chart_tick_stride(1, 10, 20), 2);
}

CTEST_SUITE("chart_axis",
            {"the_axis_labels_are_clear_at_every_size", the_axis_labels_are_clear_at_every_size},
            {"the_numbers_along_the_bottom_are_clear", the_numbers_along_the_bottom_are_clear},
            {"fewer_ticks_keep_both_ends", fewer_ticks_keep_both_ends})
