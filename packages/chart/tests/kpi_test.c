#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
    narrowest = 60,
    widest = 200,
    tall = 200,
    texts = 2
};

typedef struct {
    int32_t value;
    int32_t delta;
} Shown;

static JuiEngine engine;

static void kpi_in(uint32_t width) {
    chart_screen(&engine, chart_kpi);
    kit_viewport(&engine, width, tall);
    kit_slot_text(&engine, slot_chart, chart_kpi_label, "Guests");
}

static void show(const Shown *shown) {
    kit_slot_number(&engine, slot_chart, chart_kpi_value, shown->value);
    kit_slot_number(&engine, slot_chart, chart_kpi_delta, shown->delta);
    jui_engine_frame(&engine);
}

static uint32_t check_left(ctest_t *test, uint32_t wanted) {
    uint32_t seen = 0;
    uint32_t left = wanted;
    for (uint32_t index = 0; index < engine.frame.draw_count && seen < texts; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_text) {
            left = left == 0 ? sdk_left(draw->point) : left;
            CHECK_EQ_U64(test, sdk_left(draw->point), left);
            seen++;
        }
    }
    CHECK_EQ_U64(test, seen, texts);
    return left;
}

static void the_texts_begin_at_one_place_whatever_the_figure(ctest_t *test) {
    static const Shown shown[] = {{9, 0}, {42, 5}, {99400, 125}, {128400, -125}, {-1234567, 1125}, {2147483647, -99999}, {7, 0}};
    for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
        (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density);
        uint32_t before = 0;
        for (uint32_t width = narrowest; width <= widest; width++) {
            uint32_t left = 0;
            kpi_in(width);
            for (uint32_t index = 0; index < sizeof shown / sizeof shown[0]; index++) {
                show(&shown[index]);
                left = check_left(test, left);
            }
            CHECK(test, left >= before);
            before = left;
        }
        CHECK_EQ_U64(test, before, jui_host_token(sdk_token_card_padding));
    }
}

CTEST_SUITE("chart_kpi", {"the_texts_begin_at_one_place_whatever_the_figure", the_texts_begin_at_one_place_whatever_the_figure})
