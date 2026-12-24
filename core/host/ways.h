#ifndef JUI_CORE_HOST_WAYS_H
#define JUI_CORE_HOST_WAYS_H

#include <stdint.h>

typedef enum {
    jui_way_colour,
    jui_way_opens,
    jui_way_covers,
    jui_way_moves,
    jui_way_count
} JuiWay;

enum { jui_way_steps = 24, jui_way_end = 256 };

uint32_t jui_host_way(uint32_t kind, uint32_t step);

#endif
