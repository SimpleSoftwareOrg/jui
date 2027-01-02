#include "core/scroll/scroll.h"

enum {
    curve_fewest = 3,
    line_fewest = 2,
    place_reach = 2048 * jui_velocity_sub,
    us_per_ms = 1000,
    half_ms = 500,
    ms_per_second = 1000,
    speed_reach = 1000000,
    turn_least = 4 * jui_velocity_sub,
    places_per_second = 1000000 / jui_velocity_sub,
    before_share = 7,
    first_share = 12,
    all_shares = 20,
    smooth_share = 4,
    smooth_least = 1262,
    touch_us = 8333,
    slow_touch_us = 16667,
    lift_us = 2000
};

typedef struct {
    int64_t count;
    int64_t time;
    int64_t square;
    int64_t cube;
    int64_t fourth;
    int64_t place;
    int64_t place_time;
    int64_t place_square;
} FitSums;

void jui_velocity_clear(JuiVelocity *velocity) {
    velocity->count = 0;
    velocity->next = 0;
}

void jui_velocity_add(JuiVelocity *velocity, uint64_t time, uint32_t place) {
    velocity->time[velocity->next] = time;
    velocity->place[velocity->next] = place;
    velocity->next = (velocity->next + 1) % jui_velocity_samples;
    velocity->count = velocity->count < jui_velocity_samples ? velocity->count + 1 : velocity->count;
}

__attribute__((noinline)) static uint32_t slot_back(const JuiVelocity *velocity, uint32_t back) {
    return (velocity->next + jui_velocity_samples - 1 - back) % jui_velocity_samples;
}

void jui_velocity_told(JuiVelocity *velocity, uint64_t time, uint32_t place) {
    if (velocity->count == 0 || velocity->place[slot_back(velocity, 0)] != place) {
        jui_velocity_add(velocity, time, place);
    }
}

static int64_t within(int64_t value, int64_t reach) {
    return value > reach ? reach : (value < -reach ? -reach : value);
}

static void add_sample(FitSums *sums, int64_t time, int64_t place) {
    int64_t square = time * time;
    sums->count += 1;
    sums->time += time;
    sums->square += square;
    sums->cube += square * time;
    sums->fourth += square * square;
    sums->place += place;
    sums->place_time += place * time;
    sums->place_square += place * square;
}

static FitSums gather(const JuiVelocity *velocity) {
    FitSums sums = {0, 0, 0, 0, 0, 0, 0, 0};
    uint32_t newest = slot_back(velocity, 0);
    uint64_t newer_time = velocity->time[newest];
    for (uint32_t back = 0; back < velocity->count; back++) {
        uint32_t slot = slot_back(velocity, back);
        uint64_t age = velocity->time[newest] - velocity->time[slot];
        if (age > jui_velocity_horizon_us || newer_time - velocity->time[slot] > jui_velocity_stopped_us) {
            break;
        }
        newer_time = velocity->time[slot];
        int64_t place = within((int64_t)velocity->place[slot] - velocity->place[newest], place_reach);
        add_sample(&sums, -(int64_t)((age + half_ms) / us_per_ms), place);
    }
    return sums;
}

static int64_t per_second(int64_t numerator, int64_t denominator) {
    int64_t whole = within(numerator / denominator, (int64_t)speed_reach * jui_velocity_sub);
    return whole * ms_per_second + numerator % denominator * ms_per_second / denominator;
}

static int64_t curve_numerator(const FitSums *sums) {
    int64_t outer = sums->time * sums->fourth - sums->square * sums->cube;
    int64_t even = sums->count * sums->fourth - sums->square * sums->square;
    int64_t inner = sums->count * sums->cube - sums->time * sums->square;
    return sums->place_time * even - sums->place * outer - sums->place_square * inner;
}

static int64_t curve_determinant(const FitSums *sums) {
    int64_t outer = sums->time * sums->fourth - sums->square * sums->cube;
    int64_t upper = sums->square * sums->fourth - sums->cube * sums->cube;
    int64_t lower = sums->time * sums->cube - sums->square * sums->square;
    return sums->count * upper - sums->time * outer + sums->square * lower;
}

static bool fit_curve(const FitSums *sums, int64_t *slope) {
    int64_t determinant = curve_determinant(sums);
    bool fitted = sums->count >= curve_fewest && determinant != 0;
    *slope = fitted ? per_second(curve_numerator(sums), determinant) : 0;
    return fitted;
}

static int64_t fit_line(const FitSums *sums) {
    int64_t numerator = sums->count * sums->place_time - sums->time * sums->place;
    int64_t determinant = sums->count * sums->square - sums->time * sums->time;
    return sums->count >= line_fewest && determinant != 0 ? per_second(numerator, determinant) : 0;
}

static int64_t last_way(const JuiVelocity *velocity) {
    int64_t newest = velocity->place[slot_back(velocity, 0)];
    for (uint32_t back = 1; back < velocity->count; back++) {
        int64_t way = newest - velocity->place[slot_back(velocity, back)];
        if (way >= turn_least || way <= -turn_least) {
            return way;
        }
    }
    return 0;
}

static bool against(int64_t slope, int64_t way) {
    return (slope > 0 && way < 0) || (slope < 0 && way > 0);
}

int64_t jui_velocity_estimate(const JuiVelocity *velocity, uint64_t now) {
    uint64_t newest = velocity->time[slot_back(velocity, 0)];
    if (velocity->count == 0 || now < newest || now - newest > jui_velocity_stopped_us) {
        return 0;
    }
    FitSums sums = gather(velocity);
    int64_t slope = 0;
    if (!fit_curve(&sums, &slope)) {
        slope = fit_line(&sums);
    }
    bool thrown_back = against(slope, -sums.place) && against(slope, last_way(velocity));
    return thrown_back ? 0 : within(slope / jui_velocity_sub, speed_reach);
}

static uint64_t step_time(const JuiVelocity *velocity, uint32_t back) {
    return back + 1 < velocity->count ? velocity->time[slot_back(velocity, back)] - velocity->time[slot_back(velocity, back + 1)] : 0;
}

static bool rested(const JuiVelocity *velocity, uint32_t back) {
    bool rest = false;
    for (uint32_t newer = 0; newer < back; newer++) {
        rest = rest || step_time(velocity, newer) > jui_velocity_stopped_us;
    }
    return rest;
}

static int64_t step_speed(const JuiVelocity *velocity, uint32_t back, int64_t otherwise) {
    int64_t span = (int64_t)step_time(velocity, back);
    int32_t way = (int32_t)(velocity->place[slot_back(velocity, back)] - velocity->place[slot_back(velocity, back + 1)]);
    return span > 0 && !rested(velocity, back) ? (int64_t)way * places_per_second / span : otherwise;
}

static uint64_t quiet_touches(const JuiVelocity *velocity, uint64_t now) {
    uint64_t step = step_time(velocity, 0);
    uint64_t every = step < touch_us ? touch_us : (step > slow_touch_us ? slow_touch_us : step);
    uint64_t quiet = now - velocity->time[slot_back(velocity, 0)];
    return quiet > lift_us ? (quiet - lift_us) / every : 0;
}

int64_t jui_velocity_ios(const JuiVelocity *velocity, uint64_t now) {
    uint64_t quiet = quiet_touches(velocity, now);
    uint32_t back = quiet > 0 ? 0 : 1;
    int64_t newest = quiet > 0 ? 0 : step_speed(velocity, 0, 0);
    int64_t before = quiet > 1 ? 0 : step_speed(velocity, back, newest);
    int64_t speed = newest + before * before_share + step_speed(velocity, back + 1, before) * first_share;
    int64_t smooth = newest + before * smooth_share;
    return smooth <= smooth_least && smooth >= -smooth_least ? 0 : speed / all_shares;
}
