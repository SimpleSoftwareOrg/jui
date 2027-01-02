#include "glide.h"

enum {
    longest_step_us = 100000,
    first_step_us = 33000,
    android_min_speed = 50,
    android_max_speed = 8000,
    per_mille = 1000,
    per_million = glide_million,
    ios_loss = 500,
    ios_stop_speed = 10,
    normal_flicks = 3,
    gain_most = 16 * per_mille,
    gain_way = 216,
    gain_whole = 480,
    series_slowest = 550,
    spring_pull = 118778,
    spring_damping = 21760,
    step_gain = 90,
    lift_loss = 10,
    edge_loss = 22,
    settle_place = 500000,
    settle_speed = 10 * per_million,
    settle_age = 50,
    halves = 2,
    travel_whole = 8 * per_million,
    travel_parts = glide_raw_parts * per_million
};

static bool desktop_profile(const JuiEngine *engine) {
    return engine->preferences_record.scroll == records_scroll_desktop;
}

static bool reduced(const JuiEngine *engine) {
    return engine->preferences_record.motion == records_motion_reduced;
}

int32_t glide_part(const JuiEngine *engine, int64_t rest) {
    return engine->scale > jui_scale_unit ? jui_signed_part(rest * engine->scale / travel_parts) : 0;
}

void glide_past(JuiEngine *engine, int64_t past) {
    JuiDrag *drag = &engine->drag;
    int64_t most = per_million - 1;
    bool parts = engine->scale > jui_scale_unit;
    int64_t whole = (past + (parts ? (past > 0 ? most : -most) : 0)) / per_million;
    drag->over = jui_signed_part(whole);
    drag->fine = glide_part(engine, past - whole * per_million);
}

int64_t glide_exact(const JuiEngine *engine, int64_t whole) {
    return whole * per_million + (int64_t)engine->drag.fine * travel_parts / glide_scale(engine);
}

bool glide_bouncy(const JuiEngine *engine) {
    return glide_ios(engine) && !reduced(engine);
}

static void spring_from(JuiDrag *drag, int64_t place, int64_t speed) {
    drag->springing = true;
    drag->spring_age = 0;
    drag->spring_place = place;
    drag->spring_speed = speed + speed / step_gain;
    drag->gliding = false;
}

__attribute__((minsize)) static void speed_up(JuiDrag *drag) {
    int64_t travel = glide_magnitude((int64_t)drag->last - scroll_along(drag->pan.start, drag->axis)) - ios_slop;
    uint32_t way = parts_min(jui_unsigned_part(travel), gain_way);
    bool again = drag->velocity >= series_slowest && drag->forward == drag->carried_forward;
    drag->flicks = again ? drag->flicks : 0;
    uint32_t more = drag->flicks >= normal_flicks ? (drag->flicks - 1) * way * per_mille / gain_whole : 0;
    drag->gain = drag->flicks > 0 ? parts_min(drag->gain + more, gain_most) : per_mille;
    drag->flicks++;
}

static void fling_ios(JuiEngine *engine, bool dragged) {
    JuiDrag *drag = &engine->drag;
    int64_t outward = drag->forward ? (int64_t)drag->velocity * per_million : -(int64_t)drag->velocity * per_million;
    if (drag->over != 0) {
        int64_t place = glide_exact(engine, drag->over);
        spring_from(drag, place, (dragged ? outward : 0) - place * lift_loss);
        return;
    }
    speed_up(drag);
    uint32_t speed = drag->velocity * drag->gain;
    drag->speed = speed - speed / per_mille;
    drag->travel = jui_signed_part((int64_t)drag->fine * (drag->forward ? travel_parts : -travel_parts) / glide_scale(engine));
    drag->gliding = dragged && !reduced(engine) && drag->velocity > 0;
}

static void fling_spline(JuiEngine *engine, bool dragged) {
    JuiDrag *drag = &engine->drag;
    drag->gliding = dragged && !reduced(engine) && !desktop_profile(engine) && drag->velocity >= android_min_speed;
    JuiFling fling = jui_fling_spline(drag->gliding ? parts_min(drag->velocity, android_max_speed) : 0);
    drag->fling_duration = jui_unsigned_of(fling.duration);
    drag->fling_distance = jui_unsigned_of(fling.distance);
    drag->travelled = 0;
}

bool glide_fling(JuiEngine *engine, bool dragged) {
    JuiDrag *drag = &engine->drag;
    if (glide_ios(engine)) {
        fling_ios(engine, dragged);
    } else {
        fling_spline(engine, dragged);
    }
    drag->over = drag->springing ? drag->over : 0;
    return drag->gliding && glide_ios(engine);
}

static bool spline_glide(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint64_t elapsed = time > drag->motion_clock ? time - drag->motion_clock : 0;
    JuiFling fling = {drag->fling_duration, drag->fling_distance};
    uint32_t travel = jui_unsigned_of(jui_fling_travel(fling, elapsed));
    uint32_t step = travel > drag->travelled ? travel - drag->travelled : 0;
    drag->travelled = travel;
    bool blocked = step > 0 && scroll_step(engine, scroll, step, drag->forward ? 0 : scroll_step_back) > 0;
    return !blocked && elapsed < drag->fling_duration;
}

static void bounce_at_edge(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    int64_t speed = (int64_t)drag->speed * per_mille / drag->gain * per_mille;
    if (scroll->row == 0 && glide_bouncy(engine)) {
        spring_from(drag, 0, drag->forward ? speed : -speed);
    }
}

static bool ios_glide_on(JuiEngine *engine, const JuiScroll *scroll, uint32_t way) {
    JuiDrag *drag = &engine->drag;
    drag->travel += (int32_t)way;
    int32_t step = drag->travel / per_million;
    drag->travel %= per_million;
    bool blocked = step > 0 && scroll_step(engine, scroll, (uint32_t)step, drag->forward ? 0 : scroll_step_back) > 0;
    if (blocked) {
        bounce_at_edge(engine, scroll);
    }
    return !blocked;
}

static bool ios_glide_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    if (!ios_glide_on(engine, scroll, drag->speed)) {
        return false;
    }
    uint32_t slowest = ios_stop_speed * drag->gain;
    drag->speed -= (drag->speed + ios_loss / halves) / ios_loss;
    if (drag->speed >= slowest) {
        return true;
    }
    drag->speed = slowest;
    return engine->scale > jui_scale_unit && (uint32_t)drag->travel >= drag->speed;
}

static bool ios_glide_part(JuiEngine *engine, const JuiScroll *scroll, uint32_t part) {
    JuiDrag *drag = &engine->drag;
    uint32_t way = drag->speed / per_mille * part;
    bool free = ios_glide_on(engine, scroll, way);
    uint32_t place = (uint32_t)(drag->forward ? drag->travel : -drag->travel) + travel_whole;
    drag->fine = (int32_t)(place / glide_raw_parts * engine->scale / per_million) - (int32_t)(engine->scale / halves);
    drag->travel -= (int32_t)way;
    return free;
}

static int64_t bounded(int64_t place, uint32_t extent) {
    int64_t most = (int64_t)extent * per_million;
    return place > most ? most : (place < -most ? -most : place);
}

static void glide_back(JuiDrag *drag) {
    int64_t speed = glide_magnitude(drag->spring_speed) / per_mille;
    drag->speed = jui_unsigned_part(speed - speed / edge_loss);
    drag->forward = drag->spring_speed > 0;
    drag->travel = 0;
    drag->gain = per_mille;
    drag->flicks = 0;
    drag->springing = false;
    drag->gliding = true;
}

static void spring_step(JuiDrag *drag) {
    int64_t start = drag->spring_place;
    int64_t pull = spring_pull * drag->spring_place + spring_damping * drag->spring_speed;
    drag->spring_speed -= pull / per_million;
    int64_t place = drag->spring_place + drag->spring_speed / per_mille;
    drag->spring_place = bounded(place, drag->extent);
    drag->spring_speed = drag->spring_place == place ? drag->spring_speed : 0;
    drag->spring_age++;
    if ((start < 0 && place > 0) || (start > 0 && place < 0)) {
        glide_back(drag);
        return;
    }
    bool slow = glide_magnitude(drag->spring_speed) < settle_speed;
    drag->springing = drag->spring_age < settle_age || !slow || glide_magnitude(place) >= settle_place;
}

static void glide_one(JuiEngine *engine, const JuiScroll *scroll) {
    if (engine->drag.gliding && glide_ios(engine)) {
        engine->drag.gliding = ios_glide_step(engine, scroll);
    }
    if (engine->drag.springing) {
        spring_step(&engine->drag);
    }
}

__attribute__((noinline)) bool jui_engine_gliding(const JuiEngine *engine) {
    return engine->drag.gliding || engine->drag.springing;
}

void scroll_let_go(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    drag->gliding = false;
    drag->springing = false;
    if (!drag->pressed) {
        glide_rest(engine);
    }
    drag->over = drag->pressed ? drag->over : 0;
}

static void forget_stall(JuiEngine *engine, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint64_t shown = engine->clock > drag->motion_clock ? engine->clock : drag->motion_clock;
    if (jui_engine_gliding(engine) && time > shown + longest_step_us) {
        drag->motion_clock += time - shown - longest_step_us;
    }
}

static void ios_glide(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint32_t due = time > drag->motion_clock ? jui_unsigned_of(time - drag->motion_clock) : 0;
    drag->motion_clock += due - due % per_mille;
    for (uint32_t i = due / per_mille; i > 0 && jui_engine_gliding(engine); i--) {
        glide_one(engine, scroll);
    }
    bool parts = engine->scale > jui_scale_unit;
    uint32_t part = parts ? due % per_mille : 0;
    int64_t place = drag->spring_place + drag->spring_speed / per_million * part;
    glide_past(engine, drag->springing ? bounded(place, drag->extent) : 0);
    if (drag->gliding && parts) {
        drag->gliding = ios_glide_part(engine, scroll, part);
    }
}

__attribute__((minsize)) void scroll_tick(JuiEngine *engine, uint64_t told) {
    uint64_t time = engine->clock - told > longest_step_us ? told : engine->clock;
    forget_stall(engine, time);
    engine->clock = time;
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = jui_engine_gliding(engine) ? scroll_of_place(&engine->frame, drag->place) : 0;
    if (scroll == 0) {
        scroll_let_go(engine);
        return;
    }
    drag->fine = 0;
    if (drag->gliding && !glide_ios(engine)) {
        drag->gliding = spline_glide(engine, scroll, time);
    }
    if (glide_ios(engine)) {
        ios_glide(engine, scroll, time);
    }
    scroll_mark(engine, scroll->node);
    input_scrolled(engine, scroll->node);
}

void glide_to_clock(JuiEngine *engine, uint64_t time) {
    if (engine->clock > time) {
        engine->drag.motion_clock = engine->clock - parts_min(jui_unsigned_of(engine->clock - time), first_step_us);
        scroll_tick(engine, engine->clock);
    }
}

bool jui_engine_animating(const JuiEngine *engine) {
    return jui_engine_gliding(engine) || engine->frame.ways.moving || engine->wake_at != 0 || jui_scroll_bar_fading(engine);
}
