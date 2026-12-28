#include "split_lay.h"

enum {
    halves = 2
};

typedef struct {
    int32_t begin;
    int32_t end;
    uint32_t index;
} DrawnPiece;

typedef struct {
    uint32_t first;
    uint32_t count;
    uint32_t begin;
    uint32_t end;
    uint32_t total;
} SplitRun;

typedef struct {
    uint32_t left;
    uint32_t total;
    uint32_t widths[split_lay_max_pieces];
} RunBox;

typedef struct {
    const DrawnPiece *drawn;
    const SplitRun *runs;
    uint32_t count;
    uint32_t width;
    SplitBox *boxes;
} LayContext;

static int32_t bounded(int32_t value) {
    if (value < 0) {
        return 0;
    }
    return value > split_lay_scale ? split_lay_scale : value;
}

static uint32_t collect_drawn(const SplitPiece *pieces, uint32_t count, DrawnPiece *drawn) {
    uint32_t used = 0;
    int32_t cursor = 0;
    for (uint32_t i = 0; i < count && i < split_lay_max_pieces; i++) {
        if (!pieces[i].known) {
            continue;
        }
        int32_t length = bounded(pieces[i].length);
        int32_t start = bounded(pieces[i].start);
        int32_t begin = pieces[i].has_start && start > cursor ? start : cursor;
        int32_t end = begin + length;
        end = end > split_lay_scale ? split_lay_scale : end;
        cursor = end;
        if (end > begin) {
            drawn[used] = (DrawnPiece){begin, end, i};
            used += 1;
        }
    }
    return used;
}

static uint32_t collect_runs(const DrawnPiece *drawn, uint32_t count, SplitRun *runs) {
    uint32_t used = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t begin = (uint32_t)drawn[i].begin;
        uint32_t end = (uint32_t)drawn[i].end;
        if (used > 0 && begin == runs[used - 1].end) {
            runs[used - 1].count += 1;
            runs[used - 1].end = end;
            runs[used - 1].total += end - begin;
            continue;
        }
        runs[used] = (SplitRun){i, 1, begin, end, end - begin};
        used += 1;
    }
    return used;
}

static uint32_t rounded_scaled(uint32_t value, uint32_t width) {
    return (value * width + split_lay_scale / halves) / split_lay_scale;
}

static void distribute(const SplitRun *run, const DrawnPiece *drawn, uint32_t room, uint32_t *widths) {
    uint32_t cumulative = 0;
    uint32_t previous = 0;
    for (uint32_t i = 0; i < run->count; i++) {
        uint32_t begin = (uint32_t)drawn[run->first + i].begin;
        uint32_t end = (uint32_t)drawn[run->first + i].end;
        cumulative += end - begin;
        uint32_t place = cumulative * room / run->total;
        widths[i] = place - previous;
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

static void raise_widths(uint32_t *widths, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (widths[i] >= split_lay_min_width) {
            continue;
        }
        uint32_t need = split_lay_min_width - widths[i];
        widths[i] = split_lay_min_width;
        while (need > 0) {
            uint32_t donor = longest_donor(widths, count, i);
            if (donor == count) {
                break;
            }
            uint32_t take = widths[donor] - split_lay_min_width;
            take = take > need ? need : take;
            widths[donor] -= take;
            need -= take;
        }
    }
}

static void fill_widths(uint32_t *widths, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        widths[i] = split_lay_min_width;
    }
}

static void lay_run(const SplitRun *run, const DrawnPiece *drawn, uint32_t width, RunBox *box) {
    uint32_t gaps = split_lay_gap * (run->count - 1);
    uint32_t run_left = rounded_scaled(run->begin, width);
    uint32_t run_right = rounded_scaled(run->end, width);
    int32_t room = (int32_t)run_right - (int32_t)run_left - (int32_t)gaps;
    uint32_t least = split_lay_min_width * run->count;
    if (room < (int32_t)least) {
        fill_widths(box->widths, run->count);
        box->total = least + gaps;
        box->left = run_left;
        if (box->left + box->total > width) {
            box->left = box->total <= width ? width - box->total : 0;
        }
        return;
    }
    distribute(run, drawn, (uint32_t)room, box->widths);
    raise_widths(box->widths, run->count);
    box->left = run_left;
    box->total = run_right - run_left;
}

static void fit_run(const SplitRun *run, const DrawnPiece *drawn, uint32_t width, RunBox *box) {
    if (box->left + box->total <= width) {
        return;
    }
    uint32_t gaps = split_lay_gap * (run->count - 1);
    uint32_t available = box->left < width ? width - box->left : 0;
    if (available < split_lay_min_width * run->count + gaps) {
        return;
    }
    distribute(run, drawn, available - gaps, box->widths);
    raise_widths(box->widths, run->count);
    box->total = available;
}

static void put_run_boxes(const SplitRun *run, const DrawnPiece *drawn, const RunBox *box, SplitBox *boxes) {
    uint32_t cursor = box->left;
    for (uint32_t i = 0; i < run->count; i++) {
        SplitBox *out = &boxes[drawn[run->first + i].index];
        out->left = cursor;
        out->right = cursor + box->widths[i];
        out->drawn = true;
        out->round_left = i == 0;
        out->round_right = i + 1 == run->count;
        cursor = out->right + split_lay_gap;
    }
}

static void lay_runs(const LayContext *lay) {
    uint32_t previous_right = 0;
    bool has_previous = false;
    for (uint32_t i = 0; i < lay->count; i++) {
        RunBox box;
        lay_run(&lay->runs[i], lay->drawn, lay->width, &box);
        if (has_previous && box.left <= previous_right) {
            box.left += previous_right + split_lay_gap - box.left;
            fit_run(&lay->runs[i], lay->drawn, lay->width, &box);
        }
        put_run_boxes(&lay->runs[i], lay->drawn, &box, lay->boxes);
        previous_right = box.left + box.total;
        has_previous = true;
    }
}

void split_lay(const SplitPiece *pieces, uint32_t count, uint32_t width, SplitBox *boxes) {
    DrawnPiece drawn[split_lay_max_pieces];
    SplitRun runs[split_lay_max_pieces];
    uint32_t drawn_count = collect_drawn(pieces, count, drawn);
    uint32_t run_count = collect_runs(drawn, drawn_count, runs);
    for (uint32_t i = 0; i < split_lay_max_pieces; i++) {
        boxes[i] = (SplitBox){0, 0, false, false, false};
    }
    LayContext lay = {drawn, runs, run_count, width, boxes};
    lay_runs(&lay);
}
