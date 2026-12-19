#define _GNU_SOURCE 1

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "platform/native/replay/replay.h"
#include "theme/theme_axes.h"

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

static const char *const verdicts[] = {"same", "unreadable", "another build", "diverged", "no whole snapshot", "session refused"};

int app_replay(struct app_state *app) {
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
    fprintf(stderr, "jui: replay %s after %u frames%s, digest %016llx, recorded %016llx\n", verdicts[verdict.status], verdict.frames,
            verdict.from_snapshot != 0 ? " from the newest snapshot" : " from the start", (unsigned long long)verdict.found,
            (unsigned long long)verdict.expected);
    return verdict.status == replay_same && verdict.frames > 0 ? 0 : 1;
}
