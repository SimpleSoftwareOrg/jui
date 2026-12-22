#ifndef JUI_PLATFORM_LINUX_LAUNCH_LAUNCH_H
#define JUI_PLATFORM_LINUX_LAUNCH_LAUNCH_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/transport/transport.h"

enum {
    launch_exit_ok = 0,
    launch_exit_check_failed = 1,
    launch_exit_bad_args = 2,
    launch_exit_connect_failed = 3,
    launch_exit_disconnected = 4,
    launch_exit_setup_failed = 5
};

enum {
    launch_theme_ant = 0,
    launch_theme_material = 1
};

enum {
    launch_mode_light = 0,
    launch_mode_dark = 1
};

enum {
    launch_url_bytes = 1024,
    launch_title_bytes = 32
};

typedef struct {
    const char *stream_url;
    const char *action_url;
    const char *fonts;
    const char *script;
    const char *shot;
    const char *upload;
    const char *timing;
    const char *title;
    uint32_t frame_limit;
    uint32_t theme;
    uint32_t mode;
    bool connect_used;
    bool exit_on_disconnect;
    char upload_buffer[launch_url_bytes];
} LaunchOptions;

typedef struct {
    bool stop;
    int32_t code;
} LaunchWatch;

typedef struct {
    bool bad_arguments;
    bool url_refused;
    bool setup_failed;
    LaunchWatch watch;
    bool short_run;
    bool script_failed;
    bool script_incomplete;
    uint32_t missing_glyphs;
    uint32_t validation_messages;
    bool timing_failed;
    bool upload_failed;
} LaunchOutcome;

extern const char launch_usage[];

bool launch_title_fits(const char *title);
bool launch_parse(LaunchOptions *options, int argc, char **argv);
LaunchWatch launch_watch(const LaunchOptions *options, const TransportStatus *status);
int32_t launch_exit_code(const LaunchOutcome *outcome);

#endif
