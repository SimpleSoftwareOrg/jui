#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
    narrow = 120,
    wide = 400,
    tall = 900,
    chart_tall = 160,
    few = 5,
    many = 40,
    names_most = 64,
    legend_gap = 12
};

typedef struct {
    SdkPoint points[names_most];
    SdkPoint middle;
    SdkPoint reach;
    uint32_t radius;
    uint32_t count;
    uint32_t cut;
} Seen;

static JuiEngine engine;

static void pie_in(uint32_t width, uint32_t height, uint32_t count) {
    static const char *const words[] = {"Bar", "Kitchen", "Tickets", "Cloakroom", "Other"};
    static const char *names[many];
    static int32_t shares[many];
    for (uint32_t index = 0; index < count; index++) {
        names[index] = words[index % few];
        shares[index] = 2;
    }
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    chart_screen(&engine, chart_pie_chart);
    kit_viewport(&engine, width, height);
    chart_numbers(&engine, "/shares", shares, count);
    chart_words(&engine, "/names", names, count);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_labels, "/names");
    kit_slot_number(&engine, slot_chart, chart_pie_chart_height, chart_tall);
    jui_engine_frame(&engine);
}

static bool ends_cut(const JuiDraw *draw) {
    static const uint8_t dots[] = {0xe2, 0x80, 0xa6};
    JuiBytes text = jui_frame_text(&engine.frame, draw->text_offset, draw->text_length);
    return text.length >= sizeof dots && memcmp(text.bytes + text.length - sizeof dots, dots, sizeof dots) == 0;
}

static Seen look(void) {
    Seen seen = {.middle = 0};
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_arc && seen.radius == 0) {
            seen.middle = sdk_point(sdk_left(draw->point) / chart_quarter, sdk_top(draw->point) / chart_quarter);
            seen.radius = sdk_width(draw->size) / chart_quarter;
        }
        if (draw->kind == jui_draw_text && seen.count < names_most) {
            seen.points[seen.count] = draw->point;
            seen.cut += ends_cut(draw) ? 1 : 0;
            seen.count++;
            seen.reach = draw->point + draw->size;
        }
    }
    return seen;
}

static bool under(const Seen *seen) {
    return sdk_top(seen->points[0]) >= sdk_top(seen->middle) + seen->radius && sdk_left(seen->points[0]) < sdk_left(seen->middle);
}

static void a_legend_that_would_be_cut_goes_under_the_pie(ctest_t *test) {
    pie_in(narrow, tall, few);
    Seen seen = look();
    CHECK_EQ_U64(test, seen.count, few);
    CHECK_EQ_U64(test, seen.cut, 0);
    CHECK(test, under(&seen));
    CHECK_EQ_U64(test, seen.radius, narrow / 2);
    CHECK(test, sdk_left(seen.reach) <= narrow);
}

static void a_legend_that_fits_stays_beside_the_pie(ctest_t *test) {
    pie_in(wide, tall, few);
    Seen seen = look();
    CHECK_EQ_U64(test, seen.count, few);
    CHECK_EQ_U64(test, seen.cut, 0);
    CHECK(test, sdk_left(seen.points[0]) > sdk_left(seen.middle) + seen.radius);
    CHECK_EQ_U64(test, seen.radius, chart_tall / 2);
}

static void no_width_cuts_a_name_that_fits_alone(ctest_t *test) {
    for (uint32_t width = narrow; width <= wide; width++) {
        pie_in(width, tall, few);
        Seen seen = look();
        CHECK_EQ_U64(test, seen.count, few);
        CHECK_EQ_U64(test, seen.cut, 0);
        CHECK(test, sdk_left(seen.reach) <= width);
    }
}

static void a_long_legend_is_no_taller_than_the_chart_asked_for(ctest_t *test) {
    pie_in(narrow, tall, many);
    Seen seen = look();
    uint32_t top = sdk_top(seen.middle) + seen.radius;
    CHECK(test, under(&seen));
    CHECK(test, seen.count > 1 && seen.count < many);
    CHECK(test, sdk_top(seen.reach) <= top + legend_gap + chart_tall);
}

static uint32_t swatch_under_the_tip(void) {
    uint32_t colour = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        colour = engine.frame.draws[index].kind == jui_draw_arc ? engine.frame.draws[index].style : colour;
    }
    return colour;
}

static uint32_t card_end(void) {
    uint32_t end = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        end = draw->kind == jui_draw_rect && draw->style == sdk_box_card ? sdk_top(draw->point + draw->size) : end;
    }
    return end;
}

static void a_line_of_the_legend_shows_its_slice_above_it(ctest_t *test) {
    pie_in(narrow, tall, few);
    Seen seen = look();
    for (uint32_t index = 0; index < few && index < seen.count; index++) {
        kit_pointer(&engine, records_pointer_move, sdk_left(seen.points[index]) + 1, sdk_top(seen.points[index]) + chart_swatch);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, swatch_under_the_tip(), jui_host_token(sdk_token_color_chart_1 + index));
        CHECK(test, card_end() > 0 && card_end() <= sdk_top(seen.points[0]));
    }
}

CTEST_SUITE("chart_legend",
            {"a_legend_that_would_be_cut_goes_under_the_pie", a_legend_that_would_be_cut_goes_under_the_pie},
            {"a_legend_that_fits_stays_beside_the_pie", a_legend_that_fits_stays_beside_the_pie},
            {"no_width_cuts_a_name_that_fits_alone", no_width_cuts_a_name_that_fits_alone},
            {"a_long_legend_is_no_taller_than_the_chart_asked_for", a_long_legend_is_no_taller_than_the_chart_asked_for},
            {"a_line_of_the_legend_shows_its_slice_above_it", a_line_of_the_legend_shows_its_slice_above_it})
