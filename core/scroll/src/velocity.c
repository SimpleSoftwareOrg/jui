#include "core/scroll/scroll.h"

enum {
    curve_fewest = 3,
    line_fewest = 2,
    place_reach = 2048 * jui_velocity_sub,
    us_per_ms = 1000,
    half_ms = 500,
    ms_per_second = 1000,
    speed_reach = 1000000,
    turn_least = 4 * jui_velocity_sub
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
