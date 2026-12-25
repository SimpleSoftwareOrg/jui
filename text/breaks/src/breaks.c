#include "internal.h"

enum {
    halves = 2,
    ascii_limit = 0x80,
    latin_symbols_last = 0xBF,
    multiplication = 0xD7,
    division = 0xF7,
    joiner = 0x200D,
    symbols_first = 0x2190,
    symbols_count = 0xA70,
    pictures_first = 0x1F000,
    pictures_count = 0xB00,
    flag_first = 0x1F1E6,
    flag_count = 26
};

static const uint32_t outside = ((uint32_t)breaks_line_al << breaks_line_shift) | ((uint32_t)breaks_cluster_other << breaks_cluster_shift);

static uint32_t range_of(uint32_t codepoint) {
    uint32_t low = 0;
    uint32_t high = breaks_range_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / halves;
        if ((breaks_ranges[middle] & breaks_point_mask) <= codepoint) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low == 0 ? outside : breaks_ranges[low - 1];
}

static uint32_t line_of(uint32_t codepoint) {
    return (range_of(codepoint) >> breaks_line_shift) & breaks_line_mask;
}

static uint32_t cluster_of(uint32_t codepoint) {
    return range_of(codepoint) >> breaks_cluster_shift;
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
    uint32_t action = (uint32_t)((breaks_pairs[state->before] >> (line * breaks_pair_bits)) & breaks_pair_mask);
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
    uint32_t line = line_of(codepoint);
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
    if (after < ascii_limit) {
        return before != '\r' || after != '\n';
    }
    return cluster_of(after) != breaks_cluster_extend || is_control(cluster_of(before));
}

bool breaks_pictured(uint32_t codepoint) {
    return codepoint - symbols_first < symbols_count || codepoint - pictures_first < pictures_count;
}

bool breaks_cluster_next(struct breaks_cluster *state, uint32_t codepoint) {
    bool half = codepoint - flag_first < flag_count;
    bool flag = state->flag && half;
    bool joined = state->last == joiner && breaks_pictured(codepoint);
    bool begins = !state->started || (!flag && !joined && breaks_cluster_boundary(state->last, codepoint));
    *state = (struct breaks_cluster){codepoint, true, half && !flag};
    return begins;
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
    uint32_t line = line_of(codepoint);
    return line == breaks_line_al || line == breaks_line_nu || line == breaks_line_cm || line == breaks_line_zwj;
}
