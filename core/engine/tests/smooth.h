#ifndef JUI_CORE_ENGINE_TESTS_SMOOTH_H
#define JUI_CORE_ENGINE_TESTS_SMOOTH_H

#include "kit.h"

enum {
    row_total = 120,
    view_css_width = 390,
    view_css_height = 844,
    scale_three = 3,
    frame_hz = 60,
    us_per_sec = 1000000,
    start_time = 1000000,
    flick_moves = 6,
    flick_step_dev = 75,
    drag_start_dev = 1800,
    first_id = 100
};

extern JuiEngine smooth_engine;
extern uint32_t smooth_scale;
extern int32_t smooth_way;

double smooth_size(double value);
double smooth_part(double value);
uint64_t smooth_time(uint64_t origin, uint32_t index);
void smooth_viewport(uint32_t scale);
void smooth_pointer(const RecordsPointer *src);
void smooth_touch(uint32_t phase, int32_t pos_y_units, uint64_t time);
void smooth_rows(uint32_t from, uint32_t count);
void smooth_draw(void);
void smooth_page(uint32_t scale);
double smooth_card(double previous, bool has_prev);
bool smooth_bar(double *top_out, double *height_out);
int32_t smooth_fine(void);
uint64_t smooth_begin(uint64_t origin, int32_t start_dev, int32_t lead_dev);
uint64_t smooth_go_down(uint32_t wheels);
uint64_t smooth_flick(uint64_t origin, uint32_t scale);
uint64_t smooth_show(uint64_t time);
uint64_t smooth_fine_glide(uint32_t scale, uint32_t ticks);
bool smooth_press_bar(uint64_t time);

#endif
