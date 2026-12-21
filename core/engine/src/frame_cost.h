#ifndef JUI_CORE_ENGINE_SRC_FRAME_COST_H
#define JUI_CORE_ENGINE_SRC_FRAME_COST_H

#include <stdint.h>

typedef struct {
    uint64_t build_ns;
    uint64_t constrain_ns;
    uint64_t measure_ns;
    uint64_t paint_ns;
    uint64_t tab_order_ns;
    uint64_t hit_test_ns;
    uint64_t frame_ns;
    uint32_t rebuilds;
    uint32_t tab_calls;
    uint32_t hit_calls;
    uint32_t overflows;
    uint32_t clock_failures;
} JuiFrameCost;
JuiFrameCost *jui_frame_cost_state(void);
void jui_frame_cost_reset(void);

#endif
