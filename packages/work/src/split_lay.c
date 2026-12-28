#include "split_lay.h"

enum {
    halves = 2
};

typedef struct {
    SplitBox *boxes;
    uint32_t ends[split_lay_max_pieces];
    uint32_t width;
    uint32_t begin;
    uint32_t end;
    uint32_t previous_right;
    uint8_t indices[split_lay_max_pieces];
    uint8_t count;
    bool has_previous;
} RunState;

typedef struct {
    uint32_t left;
    uint32_t total;
    uint32_t widths[split_lay_max_pieces];
} RunBox;

static int32_t bounded(int32_t value) {
    return value < 0 ? 0 : (value > split_lay_scale ? split_lay_scale : value);
}

static uint32_t round_scaled(uint32_t value, uint32_t width) {
    return (value * width + split_lay_scale / halves) / split_lay_scale;
}

static void distribute(const RunState *state, RunBox *box, uint32_t room) {
    uint32_t previous = 0;
    uint32_t total = state->end - state->begin;
    for (uint32_t i = 0; i < state->count; i++) {
        uint32_t place = (state->ends[i] - state->begin) * room / total;
        box->widths[i] = place - previous;
        previous = place;
    }
}

static uint32_t longest_donor(const uint32_t *widths, uint32_t count, uint32_t skip) {
    uint32_t pick = count;
    uint32_t most = split_lay_min_width;
    for (uint32_t i = 0; i < count; i++) {
        if (i != skip && widths[i] > most) {
            most = widths[i];
            pick = i;
        }
    }
    return pick;
}

static void raise_widths(RunBox *box, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        while (box->widths[i] < split_lay_min_width) {
            uint32_t donor = longest_donor(box->widths, count, i);
            if (donor == count) {
                return;
            }
            box->widths[donor] -= 1;
            box->widths[i] += 1;
        }
    }
}

static void lay_run(const RunState *state, RunBox *box) {
    uint32_t count = state->count;
    uint32_t gaps = split_lay_gap * (count - 1);
    uint32_t left = round_scaled(state->begin, state->width);
    uint32_t right = round_scaled(state->end, state->width);
    int32_t room = (int32_t)right - (int32_t)left - (int32_t)gaps;
    uint32_t least = split_lay_min_width * count;
    uint32_t total = right - left;
    box->left = left;
    if (room < (int32_t)least) {
        room = (int32_t)least;
        total = least + gaps;
        if (left + total > state->width) {
            box->left = total <= state->width ? state->width - total : 0;
        }
    }
    distribute(state, box, (uint32_t)room);
    raise_widths(box, count);
    box->total = total;
}

static void put_run_boxes(const RunState *state, const RunBox *box) {
    uint32_t cursor = box->left;
    for (uint32_t i = 0; i < state->count; i++) {
        SplitBox *out = &state->boxes[state->indices[i]];
        uint32_t right = cursor + box->widths[i];
        out->span = cursor | right << split_box_shift;
        out->flags = split_box_drawn | (i == 0 ? split_box_round_left : 0) |
                     (i + 1 == state->count ? split_box_round_right : 0);
        cursor = right + split_lay_gap;
    }
}

static void finish_run(RunState *state) {
    RunBox box;
    lay_run(state, &box);
    if (state->has_previous && box.left <= state->previous_right &&
        state->previous_right + split_lay_gap + box.total <= state->width) {
        box.left = state->previous_right + split_lay_gap;
    }
    put_run_boxes(state, &box);
    state->previous_right = box.left + box.total;
    state->has_previous = true;
    state->count = 0;
}

static int32_t add_piece(RunState *state, const SplitPiece *piece, int32_t cursor, uint8_t index) {
    int32_t length = bounded(piece->length);
    int32_t start = bounded(piece->start);
    int32_t begin = piece->has_start && start > cursor ? start : cursor;
    int32_t end = begin + length;
    end = end > split_lay_scale ? split_lay_scale : end;
    if (end <= begin) return end;
    if (state->count > 0 && begin != (int32_t)state->end) {
        finish_run(state);
    }
    if (state->count == 0) state->begin = (uint32_t)begin;
    state->end = (uint32_t)end;
    state->ends[state->count] = (uint32_t)end;
    state->indices[state->count] = index;
    state->count += 1;
    return end;
}

void split_lay(const SplitPiece *pieces, uint32_t count, uint32_t width, SplitBox *boxes) {
    RunState state = {boxes, {0}, width, 0, 0, 0, {0}, 0, false};
    for (uint32_t i = 0; i < count && i < split_lay_max_pieces; i++) {
        boxes[i].flags = 0;
    }
    int32_t cursor = 0;
    for (uint8_t i = 0; i < count && i < split_lay_max_pieces; i++) {
        if (pieces[i].known) {
            cursor = add_piece(&state, &pieces[i], cursor, i);
        }
    }
    if (state.count > 0) {
        finish_run(&state);
    }
}
