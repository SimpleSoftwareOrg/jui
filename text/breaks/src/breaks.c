#include "internal.h"

enum { halves = 2, ascii_limit = 0x80, latin_symbols_last = 0xBF, multiplication = 0xD7, division = 0xF7 };

static const struct breaks_range outside = {0, breaks_line_al, breaks_cluster_other};

static const struct breaks_range *range_of(uint32_t codepoint) {
    uint32_t low = 0;
    uint32_t high = breaks_range_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / halves;
        if (breaks_ranges[middle].first <= codepoint) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low == 0 ? &outside : &breaks_ranges[low - 1];
}

void breaks_line_reset(struct breaks_line *state) {
    *state = (struct breaks_line){breaks_line_al, false, false, false};
}

static bool is_hard(uint32_t line) {
    return line == breaks_line_bk || line == breaks_line_cr || line == breaks_line_lf || line == breaks_line_nl;
}

static bool is_mark(uint32_t line) {
    return line == breaks_line_cm || line == breaks_line_zwj;
}

static enum breaks_kind settle(struct breaks_line *state, uint32_t line, enum breaks_kind kind) {
    state->before = line;
    state->spaces = false;
    state->joined = line == breaks_line_zwj;
    return kind;
}

static enum breaks_kind after_hard(struct breaks_line *state, uint32_t line) {
    bool joined_pair = state->before == breaks_line_cr && line == breaks_line_lf;
    uint32_t settled = is_mark(line) ? breaks_line_al : line;
    return settle(state, settled, joined_pair ? breaks_none : breaks_mandatory);
}

static enum breaks_kind by_pair(struct breaks_line *state, uint32_t line) {
    uint32_t action = breaks_pairs[state->before][line];
    bool allowed = !state->joined && (action == breaks_direct || (action == breaks_indirect && state->spaces));
    return settle(state, line, allowed ? breaks_allowed : breaks_none);
}

static enum breaks_kind after_start(struct breaks_line *state, uint32_t line) {
    if (is_hard(line) || line == breaks_line_zw) {
        return settle(state, line, breaks_none);
    }
    if (line == breaks_line_sp) {
        state->spaces = true;
        return breaks_none;
    }
    if (is_mark(line) && !state->spaces && state->before != breaks_line_zw) {
        state->joined = line == breaks_line_zwj;
        return breaks_none;
    }
    return by_pair(state, is_mark(line) ? breaks_line_al : line);
}

enum breaks_kind breaks_line_next(struct breaks_line *state, uint32_t codepoint) {
    uint32_t line = range_of(codepoint)->line;
    if (!state->started) {
        state->started = true;
        return settle(state, is_mark(line) ? breaks_line_al : line, breaks_none);
    }
    return is_hard(state->before) ? after_hard(state, line) : after_start(state, line);
}

static bool is_control(uint32_t cluster) {
    return cluster == breaks_cluster_cr || cluster == breaks_cluster_lf || cluster == breaks_cluster_control;
}

bool breaks_cluster_boundary(uint32_t before, uint32_t after) {
    uint32_t left = range_of(before)->cluster;
    uint32_t right = range_of(after)->cluster;
    if (left == breaks_cluster_cr && right == breaks_cluster_lf) {
        return false;
    }
    return is_control(left) || is_control(right) || right != breaks_cluster_extend;
}

static bool ascii_word(uint32_t codepoint) {
    return (codepoint >= '0' && codepoint <= '9') || (codepoint >= 'A' && codepoint <= 'Z') || (codepoint >= 'a' && codepoint <= 'z') ||
           codepoint == '_';
}

bool breaks_word_part(uint32_t codepoint) {
    if (codepoint < ascii_limit) {
        return ascii_word(codepoint);
    }
    if (codepoint <= latin_symbols_last || codepoint == multiplication || codepoint == division) {
        return false;
    }
    uint32_t line = range_of(codepoint)->line;
    return line == breaks_line_al || line == breaks_line_nu || line == breaks_line_cm || line == breaks_line_zwj;
}
