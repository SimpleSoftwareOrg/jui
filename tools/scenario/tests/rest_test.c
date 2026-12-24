#include <string.h>

#include "ctest/ctest.h"
#include "core/sdk/sdk.h"
#include "records/records.h"
#include "tools/scenario/src/rest.h"

enum {
    clock_hash = 0x51a7e,
    screen_side = 400,
    box_side = 40,
    second_ms = 1000,
    minute_ms = 60000,
    window_seconds = 10,
    display_turns = 500
};

static JuiEngine engine;
static RecordsWriter writer;
static _Alignas(8) uint8_t buffer[1024];
static uint32_t sequence;
static uint32_t every_ms;
static uint32_t wakes_left;
static uint32_t painted;
static bool moves;

static SdkSize clock_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return sdk_size(box_side, box_side);
}

static void clock_paint(SdkNode node, SdkPoint point, SdkSize size) {
    painted++;
    if (wakes_left > 0) {
        wakes_left--;
        sdk_wake_after(node, every_ms);
    }
    sdk_rect(point, moves ? sdk_size(box_side, 1 + painted % box_side) : size, sdk_box_card);
}

static const SdkComponent components[] = {{0, clock_measure, clock_paint, 0, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = clock_hash, .component_count = 1, .components = components};

static void *begin(uint32_t kind) {
    records_writer_open(&writer, buffer, sizeof buffer, ++sequence);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void apply(void) {
    uint32_t length = records_writer_finish(&writer);
    (void)jui_engine_apply(&engine, (JuiBytes){buffer, length});
}

static Rest rest_of(uint32_t every, uint32_t wakes, bool moving) {
    every_ms = every;
    wakes_left = wakes;
    moves = moving;
    painted = 0;
    sequence = 0;
    jui_engine_init(&engine);
    RecordsCatalog *catalog = begin(records_kind_catalog);
    catalog->catalog_hash = clock_hash;
    catalog->catalog_id = text("https://example.org/clock.json");
    apply();
    RecordsSurfaceCreate *surface = begin(records_kind_surface_create);
    surface->surface_id = text("main");
    apply();
    RecordsViewport *viewport = begin(records_kind_viewport);
    viewport->width = screen_side;
    viewport->height = screen_side;
    viewport->scale = jui_scale_unit;
    apply();
    RecordsComponent *component = begin(records_kind_component);
    component->component_id = text("root");
    apply();
    (void)jui_engine_register(&engine, &package);
    RecordsFrame *frame = begin(records_kind_frame);
    frame->time = second_ms;
    apply();
    jui_engine_frame(&engine);
    return rest_measure(&engine);
}

static void a_still_screen_is_not_called(ctest_t *test) {
    Rest rest = rest_of(0, 0, false);
    CHECK_EQ_U64(test, painted, 1);
    CHECK_EQ_U64(test, rest.windows[0].turns, 0);
    CHECK_EQ_U64(test, rest.windows[1].turns, 0);
    CHECK(test, rest.next == UINT64_MAX);
}

static void a_screen_that_asks_at_every_tick_never_rests(ctest_t *test) {
    Rest rest = rest_of(0, UINT32_MAX, false);
    CHECK(test, rest.windows[1].turns > display_turns);
    CHECK_EQ_U64(test, rest.windows[1].drawn, 0);
    CHECK(test, strcmp(rest.cause, "component") == 0);
    rest = rest_of(0, UINT32_MAX, true);
    CHECK_EQ_U64(test, rest.windows[1].drawn, rest.windows[1].turns);
}

static void a_clock_runs_once_a_second(ctest_t *test) {
    Rest rest = rest_of(second_ms, UINT32_MAX, true);
    CHECK_EQ_U64(test, rest.windows[1].turns, window_seconds);
    CHECK_EQ_U64(test, rest.windows[1].drawn, window_seconds);
    CHECK_EQ_U64(test, rest.windows[1].most, 1);
}

static void what_ends_in_time_rests_after(ctest_t *test) {
    Rest rest = rest_of(second_ms, 3, true);
    CHECK_EQ_U64(test, rest.windows[0].turns, 3);
    CHECK_EQ_U64(test, rest.windows[1].turns, 0);
    CHECK_EQ_U64(test, rest.still_after, 3 * second_ms * second_ms);
}

static void a_late_wake_up_is_told(ctest_t *test) {
    Rest rest = rest_of(minute_ms, 1, false);
    CHECK_EQ_U64(test, rest.windows[1].turns, 0);
    CHECK_EQ_U64(test, rest.next, (uint64_t)minute_ms * second_ms);
}

CTEST_SUITE("rest",
            { "a_still_screen_is_not_called", a_still_screen_is_not_called },
            { "a_screen_that_asks_at_every_tick_never_rests", a_screen_that_asks_at_every_tick_never_rests },
            { "a_clock_runs_once_a_second", a_clock_runs_once_a_second },
            { "what_ends_in_time_rests_after", what_ends_in_time_rests_after },
            { "a_late_wake_up_is_told", a_late_wake_up_is_told })
