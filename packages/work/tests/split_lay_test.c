#include "ctest/ctest.h"
#include "packages/work/src/split_lay.h"

enum {
    test_width = 300,
    generated_count = 2000,
    seed = 12345,
    max_width = 700,
    min_generated_width = 53,
    rand_mask = 0xFFFF,
    rand_mul = 25173,
    rand_add = 13849
};

static SplitPiece piece(int32_t length) {
    return (SplitPiece){(int16_t)length, 0, true, false};
}

static SplitPiece start_piece(int32_t start, int32_t length) {
    return (SplitPiece){(int16_t)length, (int16_t)start, true, true};
}

static void layout(const SplitPiece *pieces, uint32_t count, SplitBox *boxes) {
    split_lay(pieces, count, test_width, boxes);
}

static void check_three_widths(ctest_t *test, const SplitPiece *pieces, uint32_t count, const uint32_t *wanted) {
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, count, boxes);
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < count; i++) {
        if ((boxes[i].flags & split_box_drawn) == 0) {
            continue;
        }
        CHECK_EQ_U64(test, split_box_left(&boxes[i]), wanted[drawn * 2]);
        CHECK_EQ_U64(test, split_box_right(&boxes[i]), wanted[drawn * 2 + 1]);
        drawn += 1;
    }
    CHECK_EQ_U64(test, drawn, count);
}

static void given_shares(ctest_t *test) {
    const SplitPiece pieces[] = {piece(579), piece(254), piece(167)};
    static const uint32_t wanted[] = {0, 170, 173, 247, 250, 300};
    check_three_widths(test, pieces, 3, wanted);
}

static void tiny_pieces_get_four(ctest_t *test) {
    const SplitPiece pieces[] = {piece(990), piece(5), piece(5)};
    static const uint32_t wanted[] = {0, 286, 289, 293, 296, 300};
    check_three_widths(test, pieces, 3, wanted);
}

static void one_full_piece(ctest_t *test) {
    const SplitPiece pieces[] = {piece(1000)};
    static const uint32_t wanted[] = {0, 300};
    check_three_widths(test, pieces, 1, wanted);
}

static void late_start_is_not_drawn(ctest_t *test) {
    const SplitPiece pieces[] = {start_piece(800, 200), start_piece(600, 100)};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 2, boxes);
    CHECK(test, (boxes[0].flags & split_box_drawn) != 0 && split_box_left(&boxes[0]) == 240 && split_box_right(&boxes[0]) == 300);
    CHECK(test, (boxes[1].flags & split_box_drawn) == 0);
}

static void unknown_moves_nothing(ctest_t *test) {
    const SplitPiece pieces[] = {piece(500), {0, 0, false, false}, piece(500)};
    static const uint32_t wanted[] = {0, 148, 151, 300};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 3, boxes);
    CHECK(test, (boxes[0].flags & split_box_drawn) != 0 && split_box_left(&boxes[0]) == wanted[0] && split_box_right(&boxes[0]) == wanted[1]);
    CHECK(test, (boxes[1].flags & split_box_drawn) == 0);
    CHECK(test, (boxes[2].flags & split_box_drawn) != 0 && split_box_left(&boxes[2]) == wanted[2] && split_box_right(&boxes[2]) == wanted[3]);
}

static void eight_equal_pieces(ctest_t *test) {
    SplitPiece pieces[split_lay_max_pieces];
    for (uint32_t i = 0; i < split_lay_max_pieces; i++) {
        pieces[i] = piece(125);
    }
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, split_lay_max_pieces, boxes);
    uint32_t total = 0;
    for (uint32_t i = 0; i < split_lay_max_pieces; i++) {
        uint32_t width = split_box_right(&boxes[i]) - split_box_left(&boxes[i]);
        CHECK(test, (boxes[i].flags & split_box_drawn) != 0 && (width == 34 || width == 35));
        CHECK(test, i == 0 || split_box_left(&boxes[i]) >= split_box_right(&boxes[i - 1]));
        total += width;
    }
    CHECK_EQ_U64(test, total, 279);
}

static void separate_runs(ctest_t *test) {
    const SplitPiece pieces[] = {start_piece(0, 100), start_piece(500, 100)};
    static const uint32_t wanted[] = {0, 30, 150, 180};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 2, boxes);
    CHECK(test, (boxes[0].flags & split_box_drawn) != 0 && split_box_left(&boxes[0]) == wanted[0] && split_box_right(&boxes[0]) == wanted[1]);
    CHECK(test, (boxes[1].flags & split_box_drawn) != 0 && split_box_left(&boxes[1]) == wanted[2] && split_box_right(&boxes[1]) == wanted[3]);
}

static void all_unknown_draws_nothing(ctest_t *test) {
    const SplitPiece pieces[] = {{0, 0, false, false}, {50, 10, false, true}};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 2, boxes);
    CHECK(test, (boxes[0].flags & split_box_drawn) == 0 && (boxes[1].flags & split_box_drawn) == 0);
}

static uint32_t next_rand(uint32_t *state) {
    *state = *state * rand_mul + rand_add;
    return (*state >> 8) & rand_mask;
}

static SplitPiece generated_piece(uint32_t *state) {
    uint32_t known = next_rand(state) % 7 != 0;
    int32_t length = (int32_t)(next_rand(state) % 1001);
    bool has_start = next_rand(state) % 3 == 0;
    int32_t start = has_start ? (int32_t)(next_rand(state) % 900) : 0;
    return (SplitPiece){(int16_t)length, (int16_t)start, known, has_start};
}

static void generated_pieces_stay_ordered_and_inside(ctest_t *test) {
    uint32_t state = seed;
    for (uint32_t round = 0; round < generated_count; round++) {
        uint32_t count = 1 + next_rand(&state) % split_lay_max_pieces;
        uint32_t width = min_generated_width + next_rand(&state) % (max_width - min_generated_width + 1);
        SplitPiece pieces[split_lay_max_pieces];
        SplitBox boxes[split_lay_max_pieces];
        for (uint32_t i = 0; i < count; i++) {
            pieces[i] = generated_piece(&state);
        }
        split_lay(pieces, count, width, boxes);
        uint32_t previous_right = 0;
        bool has_previous = false;
        for (uint32_t i = 0; i < count; i++) {
            if ((boxes[i].flags & split_box_drawn) == 0) {
                continue;
            }
            CHECK(test, split_box_left(&boxes[i]) < split_box_right(&boxes[i]));
            CHECK(test, split_box_right(&boxes[i]) - split_box_left(&boxes[i]) >= split_lay_min_width);
            CHECK(test, split_box_right(&boxes[i]) <= width);
            CHECK(test, !has_previous || split_box_left(&boxes[i]) >= previous_right);
            previous_right = split_box_right(&boxes[i]);
            has_previous = true;
        }
    }
}

CTEST_SUITE("split_lay",
            { "given_shares", given_shares },
            { "tiny_pieces_get_four", tiny_pieces_get_four },
            { "one_full_piece", one_full_piece },
            { "late_start_is_not_drawn", late_start_is_not_drawn },
            { "unknown_moves_nothing", unknown_moves_nothing },
            { "eight_equal_pieces", eight_equal_pieces },
            { "separate_runs", separate_runs },
            { "all_unknown_draws_nothing", all_unknown_draws_nothing },
            { "generated_pieces_stay_ordered_and_inside", generated_pieces_stay_ordered_and_inside })
