#include <stdint.h>

#include "core/components/basic/basic.h"
#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_level,
    row_y = 16,
    height = 200,
    widths = 4,
    ranges = 9,
    tries = 60,
    parts = 3,
    way = 60,
    roughly = 3
};

typedef struct {
    int32_t low;
    int32_t high;
    int32_t steps;
} Range;

static JuiEngine engine;

static const uint32_t width_of[widths] = {120, 257, 360, 803};

static const Range range_of[ranges] = {{0, 10, 0}, {0, 10, 10}, {0, 10, 5}, {0, 10, 3}, {-7, 8, 5}, {0, 100, 0}, {0, 100, 7}, {0, 5000, 0}, {1900, 2100, 40}};

static void screen(const Range *range, uint32_t width, int32_t value) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, height);
    uint32_t children[] = {slot_level};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_level, "level", "Slider");
    kit_bound(&engine, slot_level, "value", "/level");
    kit_number(&engine, slot_level, "min", range->low);
    kit_number(&engine, slot_level, "max", range->high);
    if (range->steps > 0) {
        kit_number(&engine, slot_level, "steps", range->steps);
    }
    kit_data_number(&engine, "/level", value);
    jui_engine_frame(&engine);
}

static int32_t level(void) {
    jui_frame_enter(&engine);
    return sdk_number(kit_node_of(&engine, slot_level), jui_basic_slider_value);
}

static void set(int32_t value) {
    kit_data_number(&engine, "/level", value);
    jui_engine_frame(&engine);
}

static JuiDraw thumb(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && (draw->style & ((1U << sdk_variant_shift) - 1)) == sdk_box_check_on) {
            return *draw;
        }
    }
    return (JuiDraw){0};
}

static void pointer(uint32_t phase, uint32_t left) {
    kit_pointer(&engine, phase, left, row_y);
    jui_engine_frame(&engine);
}

static int32_t pressed(uint32_t left) {
    pointer(records_pointer_down, left);
    int32_t value = level();
    pointer(records_pointer_up, left);
    return value;
}

static void press_every_thumb(ctest_t *test, const Range *range, uint32_t width) {
    screen(range, width, range->low);
    int32_t stride = 1 + (range->high - range->low) / tries;
    for (int32_t value = range->low; value <= range->high; value += stride) {
        for (uint32_t part = 0; part < parts; part++) {
            set(value);
            JuiDraw drawn = thumb();
            CHECK(test, sdk_width(drawn.size) > parts);
            CHECK_EQ_I64(test, pressed(sdk_left(drawn.point) + part * (sdk_width(drawn.size) - 1) / (parts - 1)), value);
            CHECK_EQ_I64(test, level(), value);
        }
    }
}

static void a_press_on_the_thumb_keeps_the_value(ctest_t *test) {
    for (uint32_t i = 0; i < ranges * widths; i++) {
        press_every_thumb(test, &range_of[i / widths], width_of[i % widths]);
    }
}

static int64_t apart(int64_t one, int64_t other) {
    return one > other ? one - other : other - one;
}

static int64_t nearest(const Range *range, int64_t left, int64_t usable) {
    int64_t span = range->high - range->low;
    int64_t step = range->steps > 0 ? span / range->steps : 1;
    int64_t least = INT64_MAX;
    for (int64_t offset = 0; offset <= span; offset += step) {
        int64_t distance = apart(left * span, offset * usable);
        least = distance < least ? distance : least;
    }
    return least;
}

static void press_every_place(ctest_t *test, const Range *range, uint32_t width) {
    screen(range, width, range->low);
    uint32_t size = sdk_width(thumb().size);
    int64_t usable = width - size;
    for (uint32_t left = 0; left < usable; left++) {
        set(left > usable / 2 ? range->low : range->high);
        int64_t offset = pressed(left + size / 2) - range->low;
        CHECK_EQ_I64(test, apart(left * (int64_t)(range->high - range->low), offset * usable), nearest(range, left, usable));
    }
}

static void a_press_on_the_track_takes_the_nearest_step(ctest_t *test) {
    for (uint32_t i = 0; i < ranges * widths; i++) {
        press_every_place(test, &range_of[i / widths], width_of[i % widths]);
    }
}

static void a_drag_from_the_side_of_the_thumb_keeps_that_side(ctest_t *test) {
    static const Range range = {0, 100, 0};
    screen(&range, 360, 50);
    JuiDraw drawn = thumb();
    uint32_t side = sdk_width(drawn.size) - 1;
    pointer(records_pointer_down, sdk_left(drawn.point) + side);
    for (uint32_t moved = 1; moved <= way; moved++) {
        pointer(records_pointer_move, sdk_left(drawn.point) + side + moved);
        CHECK(test, apart(sdk_left(thumb().point), sdk_left(drawn.point) + moved) <= roughly);
    }
    CHECK(test, level() > 50);
    for (uint32_t moved = way; moved > 0; moved--) {
        pointer(records_pointer_move, sdk_left(drawn.point) + side - moved);
        CHECK(test, apart(sdk_left(thumb().point), sdk_left(drawn.point) - moved) <= roughly);
    }
    pointer(records_pointer_move, sdk_left(drawn.point) + side);
    CHECK_EQ_I64(test, level(), 50);
    pointer(records_pointer_up, sdk_left(drawn.point) + side);
}

CTEST_SUITE("slider",
            { "a_press_on_the_thumb_keeps_the_value", a_press_on_the_thumb_keeps_the_value },
            { "a_press_on_the_track_takes_the_nearest_step", a_press_on_the_track_takes_the_nearest_step },
            { "a_drag_from_the_side_of_the_thumb_keeps_that_side", a_drag_from_the_side_of_the_thumb_keeps_that_side })
