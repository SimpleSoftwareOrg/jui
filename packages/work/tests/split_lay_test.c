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
    return (SplitPiece){length, 0, true, false};
}

static SplitPiece start_piece(int32_t start, int32_t length) {
    return (SplitPiece){length, start, true, true};
}

static void layout(const SplitPiece *pieces, uint32_t count, SplitBox *boxes) {
    split_lay(pieces, count, test_width, boxes);
}

static void check_three_widths(ctest_t *test, const SplitPiece *pieces, uint32_t count, const uint32_t *wanted) {
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, count, boxes);
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (!boxes[i].drawn) {
            continue;
        }
        CHECK_EQ_U64(test, boxes[i].left, wanted[drawn * 2]);
        CHECK_EQ_U64(test, boxes[i].right, wanted[drawn * 2 + 1]);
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
    CHECK(test, boxes[0].drawn && boxes[0].left == 240 && boxes[0].right == 300);
    CHECK(test, !boxes[1].drawn);
}

static void unknown_moves_nothing(ctest_t *test) {
    const SplitPiece pieces[] = {piece(500), {0, 0, false, false}, piece(500)};
    static const uint32_t wanted[] = {0, 148, 151, 300};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 3, boxes);
    CHECK(test, boxes[0].drawn && boxes[0].left == wanted[0] && boxes[0].right == wanted[1]);
    CHECK(test, !boxes[1].drawn);
    CHECK(test, boxes[2].drawn && boxes[2].left == wanted[2] && boxes[2].right == wanted[3]);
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
        uint32_t width = boxes[i].right - boxes[i].left;
        CHECK(test, boxes[i].drawn && (width == 34 || width == 35));
        CHECK(test, i == 0 || boxes[i].left >= boxes[i - 1].right);
        total += width;
    }
    CHECK_EQ_U64(test, total, 279);
}

static void separate_runs(ctest_t *test) {
    const SplitPiece pieces[] = {start_piece(0, 100), start_piece(500, 100)};
    static const uint32_t wanted[] = {0, 30, 150, 180};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 2, boxes);
    CHECK(test, boxes[0].drawn && boxes[0].left == wanted[0] && boxes[0].right == wanted[1]);
    CHECK(test, boxes[1].drawn && boxes[1].left == wanted[2] && boxes[1].right == wanted[3]);
}

static void all_unknown_draws_nothing(ctest_t *test) {
    const SplitPiece pieces[] = {{0, 0, false, false}, {50, 10, false, true}};
    SplitBox boxes[split_lay_max_pieces];
    layout(pieces, 2, boxes);
    CHECK(test, !boxes[0].drawn && !boxes[1].drawn);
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
    return (SplitPiece){length, start, known, has_start};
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
            if (!boxes[i].drawn) {
                continue;
            }
            CHECK(test, boxes[i].left < boxes[i].right);
            CHECK(test, boxes[i].right - boxes[i].left >= split_lay_min_width);
            CHECK(test, boxes[i].right <= width);
            CHECK(test, !has_previous || boxes[i].left >= previous_right);
            previous_right = boxes[i].right;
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
