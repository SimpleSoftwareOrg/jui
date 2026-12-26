#define _GNU_SOURCE 1

#include <stdio.h>
#include <string.h>

#include "platform/linux/app/src/app.h"
#include "platform/linux/app/src/replay_main.h"
#include "platform/native/replay/replay.h"
#include "theme/theme_axes.h"

enum { replay_exit_after_secret = 3 };

static _Alignas(8) uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint8_t session_bytes[replay_session_bytes];

static bool read_whole(const char *path, uint8_t *out, uint32_t capacity, uint32_t *length) {
    FILE *file = path != NULL ? fopen(path, "rb") : NULL;
    if (file == NULL) {
        return false;
    }
    size_t read = fread(out, 1, capacity, file);
    bool whole = feof(file) != 0;
    fclose(file);
    *length = (uint32_t)read;
    return whole;
}

static const char *const verdicts[] = {"same", "unreadable", "another build (the log profile may differ)", "diverged", "no whole snapshot",
                                      "session refused", "not replayable: a system fallback font drew some text",
                                      "not replayable: the snapshot was written with another state layout",
                                      "differs after a secret: the recording has stand-ins for what was typed there"};

static int replay(struct app_state *app) {
    JuiBytes log = {log_bytes, 0};
    JuiBytes session = {session_bytes, 0};
    DriverTheme theme = {app->options.theme, app->options.mode, JUI_THEME_DENSITY_COMFORTABLE};
    if (!read_whole(app->options.replay, log_bytes, sizeof log_bytes, &log.length) ||
        !read_whole(app->options.session, session_bytes, sizeof session_bytes, &session.length)) {
        fprintf(stderr, "jui: cannot read the replay log or the session (--replay, --session)\n");
        return 2;
    }
    if (!replay_start(&packages_of_app, theme) || !app_fonts_load(app)) {
        return 2;
    }
    ReplayVerdict verdict = replay_check(log, session);
    JuiReplayHeader header;
    if (jui_replay_header(log, &header) && jui_replay_fonts_late(&header)) {
        fputs("jui: fonts came late or not at all in this session, the replay is not exact\n", stderr);
    }
    fprintf(stderr, "jui: replay %s after %u frames%s, digest %016llx, recorded %016llx\n", verdicts[verdict.status], verdict.frames,
            verdict.from_snapshot != 0 ? " from the newest snapshot" : " from the start", (unsigned long long)verdict.found,
            (unsigned long long)verdict.expected);
    if (verdict.status == replay_after_secret) {
        return replay_exit_after_secret;
    }
    return verdict.status == replay_same && verdict.frames > 0 ? 0 : 1;
}

static struct app_state app;

static bool parse_theme(uint32_t *theme, const char *value) {
    if (strcmp(value, "material") == 0) {
        *theme = JUI_THEME_ID_MATERIAL;
    } else if (strcmp(value, "work") == 0) {
        *theme = JUI_THEME_ID_WORK;
    } else {
        *theme = JUI_THEME_ID_ANT;
        return strcmp(value, "ant") == 0;
    }
    return true;
}

static bool option(const char *name, const char *value) {
    struct app_options *options = &app.options;
    if (strcmp(name, "--replay") == 0) {
        options->replay = value;
    } else if (strcmp(name, "--session") == 0) {
        options->session = value;
    } else if (strcmp(name, "--fonts") == 0) {
        options->fonts = value;
    } else if (strcmp(name, "--theme") == 0) {
        return parse_theme(&options->theme, value);
    } else {
        return false;
    }
    return true;
}

int app_replay_main(int argc, char **argv) {
    app.options.theme = JUI_THEME_ID_ANT;
    app.options.mode = JUI_THEME_MODE_LIGHT;
    for (int index = 1; index < argc; index++) {
        bool dark = strcmp(argv[index], "--dark") == 0;
        app.options.mode = dark ? JUI_THEME_MODE_DARK : app.options.mode;
        if (!dark && (index + 1 >= argc || !option(argv[index], argv[index + 1]))) {
            fputs("usage: jui-replay --replay LOG --session FILE.jsonl [--fonts DIR] [--theme ant|material|work] [--dark]\n", stderr);
            return 2;
        }
        index += dark ? 0 : 1;
    }
    return replay(&app);
}
