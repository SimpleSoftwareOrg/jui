#ifndef JUI_PLATFORM_LINUX_APP_STATUS_H
#define JUI_PLATFORM_LINUX_APP_STATUS_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/access/access.h"
#include "render/render.h"
#include "text/layout/layout.h"

enum app_status_constants {
    app_status_height = 28,
    app_status_bytes = 64,
    app_status_node_id = 0x7ffffffe,
    app_chrome_side = 128,
    app_status_wait_min_ms = 10,
    app_status_wait_max_ms = 1000,
};

enum app_status_phase {
    app_status_connected = 0,
    app_status_waiting = 1,
    app_status_connecting = 2,
};

struct app_status_view {
    uint32_t phase;
    uint32_t seconds;
    char text[app_status_bytes];
};

struct app_status_input {
    bool exit_on_disconnect;
    uint32_t transport_state;
    uint32_t failures;
    uint32_t seconds;
    uint32_t interval_seconds;
};

struct app_status_place {
    int32_t top;
    int32_t width;
    int32_t height;
};

struct app_status_bar {
    struct text_atlas *atlas;
    const struct text_font *font;
    struct render_list *list;
    struct render_instance *storage;
    uint32_t capacity;
    const char *text;
    int32_t width;
    int32_t height;
    int32_t buffer_width;
    int32_t buffer_height;
    int32_t scale;
};

typedef bool (*app_status_reset_fn)(void *context);
typedef uint32_t (*app_status_paint_fn)(void *context);

struct app_status_chrome {
    struct text_atlas *atlas;
    const struct render_list *list;
    void *context;
    app_status_reset_fn reset_atlas;
    app_status_paint_fn paint_title;
    app_status_paint_fn paint_bar;
    uint8_t *pixels;
    int32_t buffer_width;
    int32_t buffer_height;
    int32_t title_rows;
    int32_t status_rows;
    bool disconnected;
    bool *bar_used_atlas;
    uint32_t title_missing;
    uint32_t bar_missing;
};

struct app_status_title {
    struct text_atlas *atlas;
    const struct text_font *regular;
    const struct text_font *strong;
    struct render_list *list;
    struct render_instance *storage;
    uint32_t capacity;
    const char *text;
};

uint32_t app_status_phase_of(bool exit_on_disconnect, uint32_t transport_state, uint32_t failures, uint32_t seconds);
void app_status_format(uint32_t phase, uint32_t seconds, char *out, uint32_t capacity);
const char *app_status_access_text(uint32_t phase);
bool app_status_step(struct app_status_view *view, const struct app_status_input *input, bool *access_changed);
bool app_status_needs_access(const AccessTree *tree, uint32_t phase);
uint32_t app_status_pack(uint8_t *buffer, uint32_t phase, struct app_status_place place);
bool app_status_apply_access(AccessTree *tree, uint32_t phase, struct app_status_place place);
bool app_status_follow_access(AccessTree *tree, uint32_t phase, struct app_status_place place);
int32_t app_status_wait(int32_t wait, bool disconnected);
uint32_t app_status_draw_bar(struct app_status_bar *bar);
uint32_t app_status_title_missing(struct app_status_title *title);
void app_status_draw_chrome(struct app_status_chrome *chrome);

#endif
