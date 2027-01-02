#ifndef JUI_CORE_SCROLL_SCROLL_H
#define JUI_CORE_SCROLL_SCROLL_H

#include <stdbool.h>
#include <stdint.h>

enum {
    jui_velocity_samples = 20,
    jui_velocity_horizon_us = 100000,
    jui_velocity_stopped_us = 40000,
    jui_velocity_sub = 16
};

typedef struct {
    uint64_t time[jui_velocity_samples];
    uint32_t place[jui_velocity_samples];
    uint32_t count;
    uint32_t next;
} JuiVelocity;

typedef struct {
    uint64_t duration;
    uint64_t distance;
} JuiFling;

void jui_velocity_clear(JuiVelocity *velocity);
void jui_velocity_add(JuiVelocity *velocity, uint64_t time, uint32_t place);
void jui_velocity_told(JuiVelocity *velocity, uint64_t time, uint32_t place);
__attribute__((warn_unused_result)) int64_t jui_velocity_estimate(const JuiVelocity *velocity, uint64_t now);
__attribute__((warn_unused_result)) int64_t jui_velocity_ios(const JuiVelocity *velocity, uint64_t now);
__attribute__((warn_unused_result)) uint64_t jui_square_root(uint64_t value);
__attribute__((warn_unused_result)) JuiFling jui_fling_spline(uint32_t speed);
__attribute__((warn_unused_result)) uint64_t jui_fling_travel(JuiFling fling, uint64_t elapsed);

#endif
