#include "tools/scenario/src/rest.h"

#include "core/draw/draw.h"

enum {
    micros_per_milli = 1000,
    micros_per_second = 1000000,
    display_micros = 16667
};

typedef struct {
    JuiEngine *engine;
    uint64_t wall;
    uint64_t opened;
    uint64_t shown;
} RestClock;

const char *rest_cause(const JuiEngine *engine) {
    if (engine->drag.gliding) {
        return "glide";
    }
    if (engine->drag.springing) {
        return "spring";
    }
    if (engine->wake_at != 0 && engine->wake_at <= jui_engine_wake_at(engine)) {
        return "component";
    }
    return jui_scroll_bar_wake(engine) <= jui_engine_wake_at(engine) ? "scrollbar" : "motion";
}

static bool turn(RestClock *clock, uint64_t time) {
    RecordsFrame record = {0};
    record.header.length = sizeof record;
    record.header.kind = records_kind_frame;
    record.time = time;
    record.wall = clock->wall + (time - clock->opened) / micros_per_milli;
    const void *bytes = &record;
    if (jui_engine_apply(clock->engine, (JuiBytes){bytes, sizeof record}) != jui_apply_ok) {
        return false;
    }
    jui_engine_frame(clock->engine);
    uint64_t digest = jui_draw_digest(clock->engine);
    bool drawn = digest != clock->shown;
    clock->shown = digest;
    return drawn;
}

static uint64_t next_turn(const JuiEngine *engine) {
    uint64_t wake = jui_engine_wake_at(engine);
    uint64_t display = engine->clock + display_micros;
    return wake > display ? wake : display;
}

static void watch(RestClock *clock, Rest *rest, uint32_t index) {
    RestWindow *window = &rest->windows[index];
    uint64_t end = clock->opened + (uint64_t)(index + 1) * rest_seconds * micros_per_second;
    uint64_t second = 0;
    uint32_t inside = 0;
    while (jui_engine_wake_at(clock->engine) < end && next_turn(clock->engine) < end) {
        uint64_t time = next_turn(clock->engine);
        rest->cause = rest_cause(clock->engine);
        inside = time / micros_per_second == second ? inside : 0;
        second = time / micros_per_second;
        window->turns++;
        inside++;
        window->most = inside > window->most ? inside : window->most;
        window->drawn += turn(clock, time) ? 1 : 0;
        rest->still_after = clock->engine->clock - clock->opened;
    }
}

Rest rest_measure(JuiEngine *engine) {
    Rest rest = {{{0, 0, 0}, {0, 0, 0}}, "nothing", 0, UINT64_MAX};
    RestClock clock = {engine, engine->wall, engine->clock, jui_draw_digest(engine)};
    for (uint32_t index = 0; index < rest_windows; index++) {
        watch(&clock, &rest, index);
    }
    uint64_t wake = jui_engine_wake_at(engine);
    rest.next = wake == UINT64_MAX ? wake : wake - clock.opened;
    return rest;
}
