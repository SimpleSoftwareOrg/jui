#include "internal.h"

#include "text/breaks/breaks.h"

enum { control_limit = 0x20 };

struct wrap_place {
    uint32_t byte;
    int32_t pen;
    int32_t ink;
};

struct wrap_state {
    struct text_lines *lines;
    struct breaks_line breaks;
    uint32_t line_start;
    int32_t line_left;
    struct wrap_place chance;
    struct wrap_place letter;
    int32_t inked_right;
    bool fits;
};

static bool is_blank(uint32_t codepoint) {
    return codepoint == ' ' || codepoint < control_limit;
}

static void emit(struct wrap_state *state, struct wrap_place place) {
    struct text_lines *lines = state->lines;
    int32_t width = place.ink - state->line_left;
    if (lines->count < lines->capacity) {
        lines->items[lines->count] = (struct text_line){state->line_start, place.byte, width < 0 ? 0 : width};
        lines->count++;
    } else {
        state->fits = false;
    }
    state->line_start = place.byte;
    state->line_left = place.pen;
}

static void note_break(struct wrap_state *state, const struct text_walk *walk) {
    enum breaks_kind kind = breaks_line_next(&state->breaks, walk->codepoint);
    struct wrap_place here = {walk->start, walk->pen, state->inked_right};
    if (kind == breaks_mandatory) {
        emit(state, here);
        state->inked_right = walk->pen;
    } else if (kind == breaks_allowed) {
        state->chance = here;
    } else if (breaks_cluster_boundary(walk->previous, walk->codepoint)) {
        state->letter = here;
    }
}

static void break_before(struct wrap_state *state, struct wrap_place place, int32_t right, int32_t width) {
    if (right - state->line_left > width && place.byte > state->line_start) {
        emit(state, place);
    }
}

static void fit_glyph(struct wrap_state *state, const struct text_walk *walk, int32_t width) {
    if (is_blank(walk->codepoint)) {
        return;
    }
    int32_t right = walk->pen + walk->advance;
    break_before(state, state->chance, right, width);
    break_before(state, state->letter, right, width);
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
    emit(&state, (struct wrap_place){span.length, 0, state.inked_right});
    return state.fits;
}
