#include "ctest/ctest.h"
#include "text/layout/layout.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { atlas_side = 256, pixel = 64, text_size = 16 * pixel, owner_node = 7 };

static uint8_t texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct font_face faces[2];
static struct text_font font;
static struct render_list list;

typedef struct {
    int32_t width;
    uint32_t signs;
} Drawn;

typedef struct {
    const char *text;
    const char *seen;
} Pair;

typedef struct {
    const char *text;
    uint32_t signs;
} Counted;

static struct text_span span_of(const char *text) {
    struct text_span span = {(const uint8_t *)text, 0};
    while (text[span.length] != 0) {
        span.length++;
    }
    return span;
}

static bool open_fonts(void) {
    bool opened = font_open(&faces[0], noto_regular_latin, (uint32_t)noto_regular_latin_len);
    opened = font_open(&faces[1], noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len) && opened;
    opened = text_atlas_reset(&atlas, texels, atlas_side) && opened;
    font.count = 2;
    for (uint32_t index = 0; index < font.count; index++) {
        font.faces[index] = &faces[index];
        font.atlas_faces[index] = text_atlas_add_face(&atlas, &faces[index]);
    }
    return opened;
}

static Drawn drawn(ctest_t *test, const char *text) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, text_size, {0, 0, 0, 255}};
    struct text_canvas canvas = {.list = &list, .atlas = &atlas};
    struct text_pen pen = {0, 0};
    uint32_t signs = text_draw(&canvas, &style, span_of(text), pen);
    return (Drawn){text_width(&style, span_of(text)), signs};
}

static void an_emoji_is_a_quarter_wider_than_the_text_is_high(ctest_t *test) {
    Drawn sign = drawn(test, "\U0001F389");
    CHECK_EQ_U64(test, (uint64_t)sign.width, text_size + text_size / 4);
}

static void check_pairs(ctest_t *test, const Pair *pairs, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        Drawn shown = drawn(test, pairs[index].text);
        Drawn wanted = drawn(test, pairs[index].seen);
        if (shown.signs != wanted.signs || shown.width != wanted.width) {
            CHECK_EQ_STR(test, pairs[index].text, pairs[index].seen);
        }
        CHECK_EQ_U64(test, shown.signs, wanted.signs);
        CHECK_EQ_U64(test, (uint64_t)shown.width, (uint64_t)wanted.width);
    }
}

static void a_sign_no_font_has_is_seen(ctest_t *test) {
    const Pair pairs[] = {
        {"FREE \U0001D5D9\U0001D5E5 \U0001F389 \u2501", "FREE \uFFFD\uFFFD \U0001F389 \U0001F389"},
        {"\u03B1\u03B2", "\uFFFD\uFFFD"},
        {"\u0436", "\u0436"},
    };
    check_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void a_cluster_has_one_sign(ctest_t *test) {
    const Pair pairs[] = {
        {"\U0001F468\u200D\U0001F469\u200D\U0001F467!", "\U0001F389!"},
        {"\U0001F44D\U0001F3FD\U0001F44D", "\U0001F389\U0001F389"},
        {"\u2764\uFE0F\u2764\uFE0F", "\U0001F389\U0001F389"},
        {"\U0001F1E7\U0001F1EC\U0001F1E9\U0001F1EA", "\U0001F389\U0001F389"},
        {"\U0001F44D\U0001F3FD\u200D\U0001F467x\U0001F467", "\U0001F389x\U0001F389"},
        {"a\u200D\U0001F389", "a\U0001F389"},
    };
    check_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void a_letter_stays_when_only_its_mark_is_missing(ctest_t *test) {
    const Pair pairs[] = {
        {"Mu\u0323ller cafe\u0331", "Muller cafe"},
        {"1\uFE0F\u20E32\uFE0F\u20E3", "12"},
        {"\u0323a", "\uFFFDa"},
        {"\u200B\u0323", "\uFFFD"},
    };
    check_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void signs_without_width_take_no_room(ctest_t *test) {
    const Pair pairs[] = {
        {"a\u200Bb\u200Dc\uFE0Fd\u200Ee\u2060f\uFEFFg", "a\u200Bb\u200Bc\u200Bd\u200Be\u200Bf\u200Bg"},
        {"\u200B\u200C\u200D\u200E\u200F\u202A\u202E\u2066\u2069\u061C\u034F\U000E0067", ""},
        {"\U0001F389\u200B\U0001F389", "\U0001F389\U0001F389"},
        {"Donau\u00ADdampf\u00AD", "Donau\u200Bdampf"},
    };
    check_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static struct text_unknown unknown_in(const char *text) {
    struct text_unknown unknown = {0};
    struct text_style style = {&font, text_size, {0, 0, 0, 255}};
    struct text_canvas canvas = {&list, &atlas, &unknown, owner_node};
    (void)text_draw(&canvas, &style, span_of(text), (struct text_pen){0, 0});
    return unknown;
}

static struct text_unknown unknown_of(ctest_t *test, const char *text) {
    CHECK(test, open_fonts());
    font.faces[font.count] = &faces[1];
    font.atlas_faces[font.count] = font.atlas_faces[1];
    CHECK_EQ_U64(test, unknown_in(text).count, 0);
    font.count++;
    return unknown_in(text);
}

static void unknown_signs_are_counted_as_a_person_sees_them(ctest_t *test) {
    const Counted counted[] = {
        {"FREE \U0001D5D9\U0001D5E5 \U0001F389 \u2501", 4},
        {"\U0001F468\u200D\U0001F469\u200D\U0001F467!", 1},
        {"\U0001F44D\U0001F3FD\u2764\uFE0F\U0001F1E7\U0001F1EC", 3},
        {"Mu\u0323ller cafe\u0331", 2},
        {"beer\u202F4\u200B \uFFFD\u00AD\t", 0},
    };
    for (uint32_t index = 0; index < sizeof counted / sizeof counted[0]; index++) {
        CHECK_EQ_U64(test, unknown_of(test, counted[index].text).count, counted[index].signs);
    }
    struct text_unknown first = unknown_of(test, counted[0].text);
    CHECK_EQ_U64(test, first.owner, owner_node);
    CHECK_EQ_U64(test, first.signs[0], 0x1D5D9);
    CHECK_EQ_U64(test, first.signs[text_unknown_kept - 1], 0x2501);
}

static void a_space_no_font_has_is_a_space(ctest_t *test) {
    const Pair pairs[] = {
        {"1\u202F000\u2009\u20AC", "1 000 \u20AC"},
        {"a\u3000b\u2003c", "a b c"},
        {"name\tprice", "name price"},
    };
    check_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void a_sign_the_browser_draws_is_not_unknown(ctest_t *test) {
    const char *text = "beer \U0001F389 \U0001F1E7\U0001F1EC";
    CHECK_EQ_U64(test, unknown_of(test, text).count, 2);
    atlas.sign_source = true;
    CHECK_EQ_U64(test, unknown_in(text).count, 0);
    atlas.sign_rows = true;
    CHECK_EQ_U64(test, unknown_in(text).count, 0);
    atlas.sign_source = false;
    atlas.sign_rows = false;
}

CTEST_SUITE("missing",
            { "an_emoji_is_a_quarter_wider_than_the_text_is_high", an_emoji_is_a_quarter_wider_than_the_text_is_high },
            { "a_sign_no_font_has_is_seen", a_sign_no_font_has_is_seen },
            { "a_cluster_has_one_sign", a_cluster_has_one_sign },
            { "a_letter_stays_when_only_its_mark_is_missing", a_letter_stays_when_only_its_mark_is_missing },
            { "signs_without_width_take_no_room", signs_without_width_take_no_room },
            { "a_sign_the_browser_draws_is_not_unknown", a_sign_the_browser_draws_is_not_unknown },
            { "unknown_signs_are_counted_as_a_person_sees_them", unknown_signs_are_counted_as_a_person_sees_them },
            { "a_space_no_font_has_is_a_space", a_space_no_font_has_is_a_space })
