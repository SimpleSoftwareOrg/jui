#include "core/scroll/scroll.h"

enum {
    curve_fewest = 3,
    line_fewest = 2,
    place_reach = 2048,
    us_per_ms = 1000,
    half_ms = 500,
    ms_per_second = 1000,
    speed_reach = 1000000,
    turn_least = 4
};

typedef struct {
    int32_t count;
    int32_t time;
    int32_t square;
    int32_t cube;
    int32_t fourth;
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

static int64_t within(int64_t value, int64_t reach) {
    return value > reach ? reach : (value < -reach ? -reach : value);
}

static int32_t age_ms(uint64_t age) {
    uint64_t left = age + half_ms;
    int32_t ms = 0;
    for (int32_t step = 64; step > 0; step >>= 1) {
        uint64_t chunk = (uint64_t)step * us_per_ms;
        if (left >= chunk) {
            left -= chunk;
            ms -= step;
        }
    }
    return ms;
}

static void add_sample(FitSums *sums, int32_t time, int64_t place) {
    int32_t square = time * time;
    sums->count += 1;
    sums->time += time;
    sums->square += square;
    sums->cube += square * time;
    sums->fourth += square * square;
    sums->place += place;
    sums->place_time += place * time;
    sums->place_square += place * square;
}

__attribute__((minsize)) static FitSums gather(const JuiVelocity *velocity, uint32_t unit) {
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
        int64_t place = within((int64_t)velocity->place[slot] - velocity->place[newest], (int64_t)place_reach * unit);
        add_sample(&sums, age_ms(age), place);
    }
    return sums;
}

__attribute__((minsize)) static int64_t per_second(int64_t numerator, int64_t denominator, uint32_t unit) {
    int64_t divisor = denominator * (int64_t)unit;
    int64_t whole = within(numerator / divisor, speed_reach);
    return whole * ms_per_second + numerator % divisor * ms_per_second / divisor;
}

static int64_t curve_numerator(const FitSums *sums) {
    int64_t outer = (int64_t)sums->time * sums->fourth - (int64_t)sums->square * sums->cube;
    int64_t even = (int64_t)sums->count * sums->fourth - (int64_t)sums->square * sums->square;
    int64_t inner = (int64_t)sums->count * sums->cube - (int64_t)sums->time * sums->square;
    return sums->place_time * even - sums->place * outer - sums->place_square * inner;
}

static int64_t curve_determinant(const FitSums *sums) {
    int64_t outer = (int64_t)sums->time * sums->fourth - (int64_t)sums->square * sums->cube;
    int64_t upper = (int64_t)sums->square * sums->fourth - (int64_t)sums->cube * sums->cube;
    int64_t lower = (int64_t)sums->time * sums->cube - (int64_t)sums->square * sums->square;
    return sums->count * upper - sums->time * outer + sums->square * lower;
}

__attribute__((minsize)) static bool fit_curve(const FitSums *sums, uint32_t unit, int64_t *slope) {
    int64_t determinant = curve_determinant(sums);
    bool fitted = sums->count >= curve_fewest && determinant != 0;
    *slope = fitted ? per_second(curve_numerator(sums), determinant, unit) : 0;
    return fitted;
}

__attribute__((minsize)) static int64_t fit_line(const FitSums *sums, uint32_t unit) {
    int64_t numerator = sums->count * sums->place_time - sums->time * sums->place;
    int64_t determinant = sums->count * sums->square - sums->time * sums->time;
    return sums->count >= line_fewest && determinant != 0 ? per_second(numerator, determinant, unit) : 0;
}

__attribute__((minsize)) static int64_t last_way(const JuiVelocity *velocity, uint32_t unit) {
    int64_t newest = velocity->place[slot_back(velocity, 0)];
    int64_t least = (int64_t)turn_least * unit;
    for (uint32_t back = 1; back < velocity->count; back++) {
        int64_t way = newest - velocity->place[slot_back(velocity, back)];
        if (way >= least || way <= -least) {
            return way;
        }
    }
    return 0;
}

static bool against(int64_t slope, int64_t way) {
    return (slope > 0 && way < 0) || (slope < 0 && way > 0);
}

__attribute__((minsize)) int64_t jui_velocity_estimate_scaled(const JuiVelocity *velocity, uint64_t now, uint32_t unit) {
    uint64_t newest = velocity->time[slot_back(velocity, 0)];
    if (velocity->count == 0 || unit == 0 || now < newest || now - newest > jui_velocity_stopped_us) {
        return 0;
    }
    FitSums sums = gather(velocity, unit);
    int64_t slope = 0;
    if (!fit_curve(&sums, unit, &slope)) {
        slope = fit_line(&sums, unit);
    }
    bool thrown_back = against(slope, -sums.place) && against(slope, last_way(velocity, unit));
    return thrown_back ? 0 : within(slope, speed_reach);
}

__attribute__((minsize)) int64_t jui_velocity_estimate(const JuiVelocity *velocity, uint64_t now) {
    return jui_velocity_estimate_scaled(velocity, now, 1);
}
