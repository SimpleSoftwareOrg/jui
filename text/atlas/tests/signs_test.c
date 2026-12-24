#include "ctest/ctest.h"
#include "text/atlas/atlas.h"

enum { side = 64, half_of_signs = text_atlas_sign_capacity / 2 };

static struct text_atlas atlas;
static uint32_t painted;
static uint32_t last;

static void paint(void) {
    uint32_t start = 0;
    while (start < atlas.new_sign_bytes) {
        last = atlas.new_signs[start];
        start += text_atlas_new_sign_head + atlas.new_signs[start + 1];
        painted++;
    }
    atlas.new_sign_bytes = 0;
}

static enum text_atlas_sign_state sign(uint32_t number, struct render_area *texels) {
    uint8_t bytes[sizeof number] = {(uint8_t)(number & 0x7f), (uint8_t)(number >> 7 & 0x7f), 1, 1};
    return text_atlas_sign(&atlas, (struct text_atlas_words){bytes, sizeof bytes}, texels);
}

static void start(ctest_t *test) {
    painted = 0;
    atlas.sign_wanted = false;
    atlas.sign_source = true;
    atlas.sign_rows = true;
    CHECK(test, text_atlas_reset(&atlas, NULL, side));
}

static uint32_t show(uint32_t first, uint32_t count) {
    struct render_area texels;
    uint32_t shown = 0;
    for (uint32_t number = first; number < first + count; number++) {
        shown += sign(number, &texels) == text_atlas_sign_ready ? 1 : 0;
        paint();
    }
    return shown;
}

static void a_sign_is_painted_once_below_the_letters(ctest_t *test) {
    start(test);
    struct render_area first;
    struct render_area again;
    CHECK_EQ_U64(test, sign(1, &first), text_atlas_sign_ready);
    CHECK_EQ_U64(test, sign(1, &again), text_atlas_sign_ready);
    paint();
    CHECK_EQ_U64(test, painted, 1);
    CHECK_EQ_U64(test, last, 0);
    CHECK(test, first.left == 0 && first.top == side);
    CHECK(test, first.left == again.left && first.top == again.top);
    CHECK(test, first.top + first.height <= text_atlas_height(&atlas));
}

static void two_signs_stand_side_by_side(ctest_t *test) {
    start(test);
    struct render_area first;
    struct render_area second;
    CHECK_EQ_U64(test, sign(1, &first), text_atlas_sign_ready);
    CHECK_EQ_U64(test, sign(2, &second), text_atlas_sign_ready);
    CHECK(test, second.left >= first.left + first.width);
}

static void a_sign_too_many_leaves_the_others_in_place(ctest_t *test) {
    start(test);
    CHECK_EQ_U64(test, show(0, text_atlas_sign_capacity + 1), text_atlas_sign_capacity);
    CHECK_EQ_U64(test, sign(text_atlas_sign_capacity, &(struct render_area){0}), text_atlas_sign_none);
    CHECK_EQ_U64(test, painted, text_atlas_sign_capacity);
    CHECK_EQ_U64(test, show(0, text_atlas_sign_capacity), text_atlas_sign_capacity);
    CHECK_EQ_U64(test, painted, text_atlas_sign_capacity);
    CHECK_EQ_U64(test, last, text_atlas_sign_capacity - 1);
    CHECK(test, !atlas.sign_wanted);
}

static void a_sign_that_left_the_page_gives_its_place(ctest_t *test) {
    start(test);
    CHECK_EQ_U64(test, show(0, text_atlas_sign_capacity), text_atlas_sign_capacity);
    text_atlas_next_frame(&atlas);
    CHECK_EQ_U64(test, show(half_of_signs, half_of_signs), half_of_signs);
    CHECK_EQ_U64(test, show(text_atlas_sign_capacity, half_of_signs), half_of_signs);
    CHECK_EQ_U64(test, show(half_of_signs, half_of_signs), half_of_signs);
    CHECK_EQ_U64(test, painted, text_atlas_sign_capacity + half_of_signs);
    text_atlas_forget(&atlas);
    CHECK_EQ_U64(test, show(half_of_signs, 1), 1);
    CHECK_EQ_U64(test, painted, text_atlas_sign_capacity + half_of_signs + 1);
}

static void what_does_not_fit_in_one_frame_comes_with_the_next(ctest_t *test) {
    start(test);
    struct render_area texels;
    uint32_t shown = 0;
    while (sign(shown, &texels) == text_atlas_sign_ready) {
        shown++;
    }
    CHECK(test, shown > 0 && shown < text_atlas_sign_capacity);
    CHECK(test, atlas.sign_wanted);
    CHECK_EQ_U64(test, sign(shown, &texels), text_atlas_sign_waiting);
    paint();
    CHECK_EQ_U64(test, sign(shown, &texels), text_atlas_sign_ready);
}

static void a_sign_longer_than_the_list_is_not_waited_for(ctest_t *test) {
    static const uint8_t bytes[text_atlas_new_sign_capacity] = {1};
    struct render_area texels;
    start(test);
    CHECK_EQ_U64(test, text_atlas_sign(&atlas, (struct text_atlas_words){bytes, sizeof bytes}, &texels), text_atlas_sign_none);
    CHECK(test, !atlas.sign_wanted);
}

static void a_sign_waits_for_the_rows_and_has_none_without_a_source(ctest_t *test) {
    struct render_area texels;
    start(test);
    atlas.sign_rows = false;
    CHECK_EQ_U64(test, sign(1, &texels), text_atlas_sign_waiting);
    CHECK(test, atlas.sign_wanted);
    CHECK(test, text_atlas_height(&atlas) == side);
    atlas.sign_wanted = false;
    atlas.sign_source = false;
    CHECK_EQ_U64(test, sign(1, &texels), text_atlas_sign_none);
    CHECK(test, !atlas.sign_wanted);
}

CTEST_SUITE("signs",
            {"two_signs_stand_side_by_side", two_signs_stand_side_by_side},
            {"a_sign_is_painted_once_below_the_letters", a_sign_is_painted_once_below_the_letters},
            {"a_sign_too_many_leaves_the_others_in_place", a_sign_too_many_leaves_the_others_in_place},
            {"a_sign_that_left_the_page_gives_its_place", a_sign_that_left_the_page_gives_its_place},
            {"what_does_not_fit_in_one_frame_comes_with_the_next", what_does_not_fit_in_one_frame_comes_with_the_next},
            {"a_sign_longer_than_the_list_is_not_waited_for", a_sign_longer_than_the_list_is_not_waited_for},
            {"a_sign_waits_for_the_rows_and_has_none_without_a_source", a_sign_waits_for_the_rows_and_has_none_without_a_source})
