#ifndef JUI_TOOLS_SCENARIO_SRC_RUNNER_H
#define JUI_TOOLS_SCENARIO_SRC_RUNNER_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "core/draw/draw.h"
#include "core/engine/engine.h"
#include "tools/scenario/invariants/invariants.h"

enum { timing_kind_message = 0, timing_kind_input = 1, timing_kind_count = 2 };

enum {
    step_records = 1,
    step_check = 2,
    step_tap = 3,
    step_options = 4,
    step_burst = 5,
    step_packages = 6,
    step_a11y = 7,
    option_check_mask = 255,
    option_checks_only = 256,
    option_extra_frames = 512,
    option_packages_late = 1024,
    option_trace_scroll = 2048,
    option_finger = 4096,
    option_painted = 8192,
    option_full_motion = 16384,
    option_beside = 32768,
    option_seed_shift = 16,
    check_raster = 1,
    step_header_bytes = 8,
    step_align = 8,
    steps_capacity = 16777216,
    path_capacity = 512,
    band_pixels = 4194304
};

typedef struct {
    const char *directory;
    uint32_t index;
    uint32_t flags;
    JuiBytes paths;
} Check;

typedef struct {
    uint32_t applied;
    uint32_t refused;
    uint32_t first_refused;
    uint32_t first_status;
} Applied;

bool runner_dump(FILE *file, JuiEngine *engine, const Applied *applied, JuiBytes paths);
bool runner_nodes(FILE *file, JuiEngine *engine);
uint32_t runner_band_rows(const char *setting, uint32_t width);
bool runner_raster(const JuiEngine *engine, const char *path);
uint32_t runner_contrast(Invariants *checks, JuiEngine *engine);
bool runner_contrast_open(void);
uint32_t runner_still(Invariants *checks, JuiEngine *engine);
bool runner_still_open(void);
const JuiDrawing *runner_still_drawing(void);
bool runner_painted(FILE *file, JuiEngine *engine);
uint32_t runner_bars_start(const JuiEngine *engine, const JuiDrawing *drawing);
void runner_bars(Invariants *checks, JuiEngine *engine, const struct render_list *list, uint32_t start);
struct raster_rows;
bool runner_frames_wanted(void);
uint64_t runner_timing_now(void);
void runner_timing_part(uint64_t started);
void runner_timing_message(void);
void runner_timing_input(void);
void runner_timing_framed(void);
bool runner_timing_write(const char *directory);
bool runner_frame_write(JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows, const char *image_path);
bool runner_fonts(void);
bool runner_messages(FILE *source, FILE *out, bool records_wanted);
bool runner_pictures(JuiDrawing *drawing, const JuiEngine *engine);
uint32_t runner_node(const JuiEngine *engine, uint32_t slot, uint32_t item);
bool runner_tap(uint32_t slot, uint32_t item, uint64_t time);
typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t action;
    uint32_t argument;
    uint32_t row;
    uint32_t column;
} AccessStep;

bool runner_a11y(const AccessStep *step);
bool runner_input_frames(void);
bool runner_finger(void);
bool runner_beside(void);
JuiApplyStatus runner_person(JuiBytes record);
bool runner_save(const char *directory, const char *name, JuiBytes bytes);
JuiEngine *session_engine(void);
typedef struct {
    uint32_t theme;
    uint32_t mode;
    uint32_t density;
} Theme;

bool session_theme(const Theme *theme);
void session_start(const Theme *theme);
JuiApplyStatus session_apply(JuiBytes record);
void session_options(uint32_t options);
void session_frame(void);
void session_packages(uint32_t bound, bool wanted);
void session_settle(void);
void session_last(void);
bool runner_found_open(const char *directory);
void runner_found(const Invariants *checks, const JuiEngine *engine);
void runner_trace_open(const char *directory);
void runner_trace_scroll(const JuiEngine *engine, uint32_t kind);
bool runner_trace_close(void);
void runner_found_echo(FILE *stream);
bool runner_found_close(void);
bool session_verify(JuiBytes steps, const char *directory);
bool runner_hex(FILE *file, const uint8_t *bytes, uint32_t length);
void runner_saved_reset(void);
void runner_saved_take(JuiEngine *engine);
bool runner_saved_dump(FILE *file);
uint32_t runner_number(const char *text);
uint32_t runner_load(const char *path, uint8_t *bytes, uint32_t capacity);

#endif
