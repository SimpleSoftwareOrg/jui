#ifndef JUI_PLATFORM_LINUX_APP_H
#define JUI_PLATFORM_LINUX_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/access/access.h"
#include "platform/linux/app/src/font_files.h"
#include "platform/linux/app/src/hold.h"
#include "platform/linux/app/src/over.h"
#include "platform/linux/app/src/status.h"
#include "platform/linux/client/client.h"
#include "platform/linux/input/input.h"
#include "platform/linux/launch/launch.h"
#include "platform/native/save/save.h"
#include "platform/linux/wayland/wayland.h"
#include "render/render.h"
#include "text/layout/layout.h"

enum app_limits {
    app_title_height = 36,
    app_border = 6,
    app_button_width = 46,
    app_hit_capacity = 8,
    app_chrome_instances = 64,
    app_chrome_faces = 2,
    app_line_bytes = 512,
    app_url_bytes = 1024,
    app_scale_unit = 120,
    app_subpixel = 64
};

enum app_hit_kind { hit_none = 0, hit_minimize, hit_maximize, hit_close, hit_title };

struct app_hit {
    uint32_t kind;
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
};

struct app_mapped {
    const uint8_t *bytes;
    uint32_t size;
};

struct app_chrome {
    struct text_atlas atlas;
    struct font_face faces[app_chrome_faces];
    struct text_font regular;
    struct text_font strong;
    struct render_list list;
    struct app_hit hits[app_hit_capacity];
    uint32_t hit_count;
    uint32_t hovered;
    uint32_t missing;
    uint32_t bar_missing;
    bool bar_used_atlas;
};

struct app_pointer {
    int32_t across;
    int32_t down;
    int64_t last_click_ms;
    struct app_over over;
    uint32_t cursor;
};

struct app_options {
    const char *stream_url;
    const char *action_url;
    const char *fonts;
    const char *script;
    const char *shot;
    const char *replay;
    const char *session;
    const char *upload;
    const char *timing;
    uint32_t frame_limit;
    uint32_t theme;
    uint32_t mode;
};

struct app_state {
    struct wayland_window *window;
    struct wayland_size size;
    struct app_options options;
    struct app_mapped files[app_font_files];
    struct app_chrome chrome;
    struct app_pointer pointer;
    LinuxInput input;
    AccessTree access;
    AppHold hold;
    uint64_t now;
    uint64_t wall;
    uint32_t frames;
    uint32_t failures;
    uint32_t copies;
    uint32_t pastes;
    struct native_save save;
    char downloads[native_save_path_bytes];
    bool dirty;
    bool moved;
    bool again;
    bool running;
    bool cpu;
    bool disconnected;
    struct app_status_view status;
    LaunchOptions launch;
    LaunchWatch watch;
};

int32_t app_device(const struct app_state *app, int32_t logical);
int32_t app_title_pixels(const struct app_state *app);
int32_t app_status_pixels(const struct app_state *app);
void app_status_sync(struct app_state *app);
void app_status_access(struct app_state *app);
bool app_fonts_load(struct app_state *app);
struct app_mapped app_map_path(const char *path);
bool app_fallback_step(struct app_state *app);

enum { fallback_path_bytes = 4096 };

typedef struct {
    char path[fallback_path_bytes];
    int32_t index;
} FallbackMatch;

bool fallback_lookup(uint32_t codepoint, FallbackMatch *match);
bool app_chrome_open(struct app_state *app);
bool app_chrome_reset_atlas(struct app_state *app);
bool app_chrome_holds(struct app_state *app, const char *title);
void app_chrome_paint(struct app_state *app);
void app_chrome_paint_status(struct app_state *app);
uint32_t app_hit_at(const struct app_state *app, int32_t across, int32_t down);
void app_input(struct app_state *app, const struct wayland_input *input);
void app_cursor(struct app_state *app);
void app_secret(struct app_state *app);
void app_tap(struct app_state *app, const AccessNode *node);
void app_activate(struct app_state *app, uint32_t identity, uint32_t action);
void app_set_text(struct app_state *app, const char *text, uint32_t length);
void app_clipboard(struct app_state *app);
void app_viewport(struct app_state *app);
void app_pin_lavapipe(void);
bool app_present(struct app_state *app, uint8_t *pixels);
uint32_t app_parts_most(void);
uint32_t app_render_stop(void);
bool app_script_open(const char *path);
bool app_script_step(struct app_state *app);
void app_script_capture(const struct app_state *app, const uint8_t *pixels);
bool app_script_done(void);
bool app_script_failed(void);
bool app_upload_replay(const char *url);
void app_save(const char *path, const uint8_t *pixels, struct wayland_size size);
void app_timing_note(uint64_t micros);
bool app_timing_write(const char *path);

#endif
