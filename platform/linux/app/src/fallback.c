#include <stdio.h>

#include "app.h"
#include "core/host/fonts.h"
#include "platform/linux/fallback/fallback.h"
#include "platform/native/driver/driver.h"
#include "text/layout/layout.h"
#include "theme/theme_axes.h"

enum { fallback_tries = 64, fallback_visible_first = 0x20 };

struct fallback_state {
    struct font_face chunks[app_font_files];
    bool chunk_open[app_font_files];
    bool opened;
    bool given;
    struct font_face system;
    FallbackMatch match;
    uint32_t tried[fallback_tries];
    uint32_t tried_count;
    uint32_t scanned_applied;
    uint32_t scanned_length;
};

static struct fallback_state state;

static void open_chunks(const struct app_state *app) {
    for (uint32_t file = 0; file < app_font_files && !state.opened; file++) {
        const struct app_mapped *mapped = &app->files[file];
        state.chunk_open[file] = mapped->bytes != NULL && font_open(&state.chunks[file], mapped->bytes, mapped->size);
    }
    state.opened = true;
}

static bool in_chunks(uint32_t codepoint) {
    for (uint32_t file = 0; file < app_font_files; file++) {
        if (state.chunk_open[file] && font_glyph(&state.chunks[file], codepoint) != 0) {
            return true;
        }
    }
    return false;
}

static bool fresh(uint32_t codepoint) {
    for (uint32_t index = 0; index < state.tried_count; index++) {
        if (state.tried[index] == codepoint) {
            return false;
        }
    }
    if (state.tried_count < fallback_tries) {
        state.tried[state.tried_count] = codepoint;
        state.tried_count++;
    }
    return state.tried_count < fallback_tries;
}

static bool adopt(const struct app_state *app, uint32_t codepoint) {
    if (!fallback_lookup(codepoint, &state.match) || state.match.index != 0) {
        return false;
    }
    struct app_mapped mapped = app_map_path(state.match.path);
    bool usable = mapped.bytes != NULL && font_open(&state.system, mapped.bytes, mapped.size) && fallback_usable(&state.system, codepoint);
    uint32_t file = app->options.theme == JUI_THEME_ID_MATERIAL ? jui_font_roboto_fallback : jui_font_noto_fallback;
    return usable && client_font(file, mapped.bytes, mapped.size);
}

static void decide(const struct app_state *app, uint32_t codepoint) {
    state.given = adopt(app, codepoint);
    if (state.given) {
        fprintf(stderr, "jui: font fallback %s for U+%04X, not replayable\n", state.match.path, codepoint);
    } else {
        fprintf(stderr, "jui: font fallback tofu for U+%04X\n", codepoint);
    }
}

static bool text_changed(JuiBytes text) {
    uint32_t applied = driver_report().applied;
    bool changed = applied != state.scanned_applied || text.length != state.scanned_length;
    state.scanned_applied = applied;
    state.scanned_length = text.length;
    return changed;
}

bool app_fallback_step(struct app_state *app) {
    JuiBytes text = driver_text();
    if (state.given || !text_changed(text)) {
        return false;
    }
    open_chunks(app);
    struct text_span span = {text.bytes, text.length};
    for (uint32_t offset = 0; offset < text.length && !state.given;) {
        uint32_t codepoint = text_decode(span, &offset);
        if (codepoint >= fallback_visible_first && !in_chunks(codepoint) && fresh(codepoint)) {
            decide(app, codepoint);
        }
    }
    return state.given;
}
