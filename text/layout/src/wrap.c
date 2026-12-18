#include "internal.h"

#include "text/breaks/breaks.h"

enum { control_limit = 0x20, nothing = 0 };

struct wrap_state {
    struct text_lines *lines;
    struct breaks_line breaks;
    uint32_t line_start;
    int32_t line_left;
    uint32_t chance;
    int32_t chance_pen;
    int32_t chance_width;
    int32_t inked_right;
    bool fits;
};

static bool is_blank(uint32_t codepoint) {
    return codepoint == ' ' || codepoint < control_limit;
}

static void emit(struct wrap_state *state, uint32_t end, int32_t width, int32_t next_left) {
    struct text_lines *lines = state->lines;
    if (lines->count < lines->capacity) {
        lines->items[lines->count] = (struct text_line){state->line_start, end, width < 0 ? 0 : width};
        lines->count++;
    } else {
        state->fits = false;
    }
    state->line_start = end;
    state->line_left = next_left;
    state->chance = nothing;
}

static void note_break(struct wrap_state *state, const struct text_walk *walk) {
    enum breaks_kind kind = breaks_line_next(&state->breaks, walk->codepoint);
    if (kind == breaks_mandatory) {
        emit(state, walk->start, state->inked_right - state->line_left, walk->pen);
        state->inked_right = walk->pen;
    } else if (kind == breaks_allowed) {
        state->chance = walk->start;
        state->chance_pen = walk->pen;
        state->chance_width = state->inked_right - state->line_left;
    }
}

static void fit_glyph(struct wrap_state *state, const struct text_walk *walk, int32_t width) {
    if (is_blank(walk->codepoint)) {
        return;
    }
    int32_t right = walk->pen + walk->advance;
    if (right - state->line_left > width && state->chance != nothing) {
        emit(state, state->chance, state->chance_width, state->chance_pen);
    }
    state->inked_right = right;
}

bool text_wrap(const struct text_style *style, struct text_span span, int32_t width, struct text_lines *lines) {
    struct wrap_state state = {.lines = lines, .fits = true};
    breaks_line_reset(&state.breaks);
    lines->count = 0;
    struct text_walk walk;
    walk_open(&walk, style, span);
    while (walk_next(&walk)) {
        note_break(&state, &walk);
        fit_glyph(&state, &walk, width);
    }
    emit(&state, span.length, state.inked_right - state.line_left, 0);
    return state.fits;
}
