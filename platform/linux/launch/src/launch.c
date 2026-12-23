#include "platform/linux/launch/launch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    frame_limit_base = 10
};

static const char default_stream_url[] = "http://127.0.0.1:8040/gallery.jsonl";
static const char default_action_url[] = "http://127.0.0.1:8040/gallery/actions";
static const char unix_prefix[] = "unix:";
static const char actions_suffix[] = "/actions";

const char launch_usage[] =
    "usage: jui-linux [--agent URL] [--actions URL] [--connect unix:PATH] [--exit-on-disconnect]\n"
    "                 [--fonts DIR] [--theme ant|material] [--dark] [--frames N] [--shot FILE.ppm]\n"
    "                 [--script FILE] [--replay-upload URL|none] [--timing FILE.json]\n"
    "                 [--title TEXT]\n";

typedef struct {
    LaunchOptions *options;
    bool agent_used;
    bool actions_used;
} LaunchParser;

static void reset_options(LaunchOptions *options) {
    memset(options, 0, sizeof *options);
    options->stream_url = default_stream_url;
    options->action_url = default_action_url;
    options->theme = launch_theme_ant;
    options->mode = launch_mode_light;
}

static bool parse_extra_option(LaunchOptions *options, const char *name, const char *value) {
    if (strcmp(name, "--replay-upload") == 0) {
        options->upload = value;
        return true;
    }
    if (strcmp(name, "--timing") == 0) {
        options->timing = value;
        return true;
    }
    if (strcmp(name, "--title") == 0) {
        options->title = value;
        return launch_title_fits(value);
    }
    return false;
}

static bool parse_url_option(LaunchParser *parser, const char *name, const char *value) {
    if (strcmp(name, "--agent") == 0) {
        parser->options->stream_url = value;
        parser->agent_used = true;
        return true;
    }
    if (strcmp(name, "--actions") == 0) {
        parser->options->action_url = value;
        parser->actions_used = true;
        return true;
    }
    if (strcmp(name, "--connect") == 0) {
        parser->options->stream_url = value;
        parser->options->connect_used = true;
        return true;
    }
    return false;
}

static bool parse_value_option(LaunchParser *parser, const char *name, const char *value) {
    LaunchOptions *options = parser->options;
    if (parse_url_option(parser, name, value)) {
        return true;
    }
    if (strcmp(name, "--fonts") == 0) {
        options->fonts = value;
        return true;
    }
    if (strcmp(name, "--script") == 0) {
        options->script = value;
        return true;
    }
    if (strcmp(name, "--shot") == 0) {
        options->shot = value;
        return true;
    }
    if (strcmp(name, "--frames") == 0) {
        options->frame_limit = (uint32_t)strtoul(value, NULL, frame_limit_base);
        return true;
    }
    if (strcmp(name, "--theme") == 0) {
        options->theme = strcmp(value, "material") == 0 ? launch_theme_material : launch_theme_ant;
        return true;
    }
    return parse_extra_option(options, name, value);
}

static bool parse_one(LaunchParser *parser, int argc, char **argv, int *index) {
    const char *name = argv[*index];
    if (strcmp(name, "--dark") == 0) {
        parser->options->mode = launch_mode_dark;
        return true;
    }
    if (strcmp(name, "--exit-on-disconnect") == 0) {
        parser->options->exit_on_disconnect = true;
        return true;
    }
    *index += 1;
    if (*index >= argc || argv[*index] == NULL) {
        return false;
    }
    return parse_value_option(parser, name, argv[*index]);
}

static void derive_upload_url(LaunchOptions *options) {
    size_t suffix_len = sizeof actions_suffix - 1;
    size_t length = options->action_url != NULL ? strlen(options->action_url) : 0;
    bool derived = options->upload == NULL && length >= suffix_len && length < sizeof options->upload_buffer &&
                   strcmp(options->action_url + length - suffix_len, actions_suffix) == 0;
    if (derived) {
        int written = snprintf(options->upload_buffer, sizeof options->upload_buffer, "%.*s/replay",
                               (int)(length - suffix_len), options->action_url);
        options->upload = written > 0 && written < (int)sizeof options->upload_buffer ? options->upload_buffer : NULL;
    }
    if (options->upload != NULL && strcmp(options->upload, "none") == 0) {
        options->upload = NULL;
    }
}

static bool finish_connect(LaunchParser *parser) {
    LaunchOptions *options = parser->options;
    size_t prefix_len = sizeof unix_prefix - 1;
    if (parser->agent_used || parser->actions_used) {
        return false;
    }
    if (strncmp(options->stream_url, unix_prefix, prefix_len) != 0) {
        return false;
    }
    options->action_url = NULL;
    derive_upload_url(options);
    return true;
}

bool launch_parse(LaunchOptions *options, int argc, char **argv) {
    if (options == NULL || (argc > 1 && argv == NULL)) {
        return false;
    }
    reset_options(options);
    LaunchParser parser = {options, false, false};
    for (int index = 1; index < argc; index++) {
        if (!parse_one(&parser, argc, argv, &index)) {
            return false;
        }
    }
    if (options->connect_used) {
        return finish_connect(&parser);
    }
    derive_upload_url(options);
    return true;
}

LaunchWatch launch_watch(const LaunchOptions *options, const TransportStatus *status) {
    LaunchWatch keep = {false, launch_exit_ok};
    if (options == NULL || !options->exit_on_disconnect || status == NULL) {
        return keep;
    }
    if (status->sessions == 0 && status->failures >= 1) {
        LaunchWatch result = {true, launch_exit_connect_failed};
        return result;
    }
    bool lost_state = status->state == transport_state_waiting || status->state == transport_state_connecting;
    if (status->sessions >= 1 && lost_state) {
        LaunchWatch result = {true, launch_exit_disconnected};
        return result;
    }
    if (status->state == transport_state_ended) {
        LaunchWatch result = {true, launch_exit_ok};
        return result;
    }
    return keep;
}

static bool check_failed(const LaunchOutcome *outcome) {
    return outcome->short_run || outcome->script_failed || outcome->script_incomplete ||
           outcome->missing_glyphs > 0 || outcome->validation_messages > 0 || outcome->timing_failed ||
           outcome->upload_failed;
}

int32_t launch_exit_code(const LaunchOutcome *outcome) {
    if (outcome == NULL) {
        return launch_exit_bad_args;
    }
    if (outcome->bad_arguments || outcome->url_refused) {
        return launch_exit_bad_args;
    }
    if (outcome->setup_failed) {
        return launch_exit_setup_failed;
    }
    bool watch_error = outcome->watch.stop &&
                       (outcome->watch.code == launch_exit_connect_failed || outcome->watch.code == launch_exit_disconnected);
    if (watch_error) {
        return outcome->watch.code;
    }
    if (check_failed(outcome)) {
        return launch_exit_check_failed;
    }
    return launch_exit_ok;
}
