#include <string.h>

#include "ctest/ctest.h"
#include "packages/shared/shared.h"
#include "packages/shared/tests/scene.h"

enum {
    tone_words = shared_tone_count - 1,
    beyond = 99,
    read_room = 32
};

static const char *const tones[tone_words] = {"quiet", "accent", "success", "warning", "error"};
static const char *const signs[shared_sign_count] = {"none", "question", "review", "waiting", "stuck", "failed",
                                                      "done", "info", "account", "machine", "folder", "item"};
static const char *const no_words[] = {"", "Accent", "accent ", "accen", "running", "failed", "warningwarning", "5", "a word much longer than all of them"};

enum {
    no_word_count = sizeof no_words / sizeof no_words[0]
};

static void each_word_of_a_row_is_read(ctest_t *test) {
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_rows, "/rows");
    scene_rows("tone", tones, tone_words);
    for (uint32_t row = 0; row < tone_words; row++) {
        CHECK_EQ_U64(test, shared_row_tone(scene_node(), scene_probe_rows, row), row + 1);
    }
    CHECK_EQ_U64(test, shared_row_sign(scene_node(), scene_probe_rows, 0), shared_sign_none);
}

static void each_sign_of_a_row_is_read(ctest_t *test) {
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_rows, "/rows");
    scene_rows("sign", signs, shared_sign_count);
    for (uint32_t row = 0; row < shared_sign_count; row++) {
        CHECK_EQ_U64(test, shared_row_sign(scene_node(), scene_probe_rows, row), row);
    }
}

static void rows_with_an_unknown_tone_are_plain(ctest_t *test) {
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_rows, "/rows");
    scene_rows("tone", no_words, no_word_count);
    for (uint32_t row = 0; row <= no_word_count; row++) {
        CHECK_EQ_U64(test, shared_row_tone(scene_node(), scene_probe_rows, row), shared_tone_plain);
        CHECK_EQ_U64(test, shared_row_sign(scene_node(), scene_probe_rows, row), shared_sign_none);
    }
}

static void a_tone_written_in_the_page_is_its_place(ctest_t *test) {
    scene_open(scene_probe(), 0);
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_plain);
    scene_number(scene_probe_word, shared_tone_error);
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_error);
    scene_number(scene_probe_word, shared_sign_item + 1);
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_plain);
    CHECK_EQ_U64(test, shared_sign(scene_node(), scene_probe_word), shared_sign_item);
    scene_number(scene_probe_word, beyond);
    CHECK_EQ_U64(test, shared_sign(scene_node(), scene_probe_word), shared_sign_none);
}

static void a_bound_tone_is_a_word(ctest_t *test) {
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_word, "/word");
    scene_data_text("/word", "success");
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_success);
    CHECK_EQ_U64(test, shared_sign(scene_node(), scene_probe_word), shared_sign_none);
    scene_data_text("/word", "running");
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_plain);
    scene_data_number("/word", shared_tone_warning);
    CHECK_EQ_U64(test, shared_tone(scene_node(), scene_probe_word), shared_tone_plain);
}

static bool reads(SdkNode node, uint32_t text, const char *words) {
    char read[read_room] = {0};
    SdkTextSpan span = {(uint8_t *)read, read_room - 1, 0};
    return sdk_text_copy(node, text, &span) == strlen(words) && strcmp(read, words) == 0;
}

static SdkNode a_row_with_label_tone_and_sign(void) {
    static const char *const labels[] = {"Build the page"};
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_rows, "/rows");
    scene_rows("label", labels, 1);
    scene_data_text("/rows/0/tone", "warning");
    scene_data_text("/rows/0/sign", "done");
    return scene_node();
}

static void a_reference_reads_the_field_that_was_named_last(ctest_t *test) {
    SdkNode node = a_row_with_label_tone_and_sign();
    uint32_t label = shared_row_field(node, scene_probe_rows, 0, "label");
    CHECK(test, reads(node, label, "Build the page"));
    CHECK_EQ_U64(test, shared_row_tone(node, scene_probe_rows, 0), shared_tone_warning);
    CHECK(test, reads(node, label, "warning"));
    CHECK_EQ_U64(test, shared_row_sign(node, scene_probe_rows, 0), shared_sign_done);
    CHECK(test, reads(node, label, "done"));
    sdk_scratch_clear();
    CHECK(test, reads(node, label, ""));
}

static void a_field_taken_after_tone_and_sign_reads_itself(ctest_t *test) {
    SdkNode node = a_row_with_label_tone_and_sign();
    CHECK_EQ_U64(test, shared_row_tone(node, scene_probe_rows, 0), shared_tone_warning);
    CHECK_EQ_U64(test, shared_row_sign(node, scene_probe_rows, 0), shared_sign_done);
    CHECK(test, reads(node, shared_row_field(node, scene_probe_rows, 0, "label"), "Build the page"));
    CHECK(test, reads(node, shared_row_field(node, scene_probe_rows, 0, "sign"), "done"));
    CHECK(test, reads(node, shared_row_field(node, scene_probe_rows, 0, "label"), "Build the page"));
}

static void a_letter_encodes_and_folds_utf8(ctest_t *test) {
    uint8_t out[shared_letter_bytes] = {0};
    scene_open(scene_probe(), 0);
    SdkNode node = scene_node();
    CHECK_EQ_U64(test, shared_letter_fold(node, ' ', out), 0);
    CHECK_EQ_U64(test, shared_letter_fold(node, 0, out), 0);
    CHECK_EQ_U64(test, shared_letter_fold(node, shared_utf8_code_max + 1, out), 0);
    CHECK_EQ_U64(test, shared_letter_fold(node, 'T', out), 1);
    CHECK_EQ_U64(test, out[0], 't');
    CHECK_EQ_U64(test, shared_letter_fold(node, 0x041E, out), 2);
    CHECK(test, memcmp(out, "\xD0\xBE", 2) == 0);
    CHECK_EQ_U64(test, shared_letter_fold(node, 0x20AC, out), 3);
    CHECK(test, memcmp(out, "\xE2\x82\xAC", 3) == 0);
    CHECK_EQ_U64(test, shared_letter_fold(node, 0x1F600, out), 4);
    CHECK(test, memcmp(out, "\xF0\x9F\x98\x80", 4) == 0);
}

static void starts_with_matches_folded_prefix_and_rejects_bad_lengths(ctest_t *test) {
    uint8_t want[shared_letter_bytes] = {0};
    scene_open(scene_probe(), 0);
    scene_text(scene_probe_label, "Отпечатай");
    SdkNode node = scene_node();
    uint32_t length = shared_letter_fold(node, 0x043E, want);
    CHECK(test, shared_starts_with(node, scene_probe_label, want, length));
    CHECK(test, !shared_starts_with(node, scene_probe_label, want, 0));
    CHECK(test, !shared_starts_with(node, scene_probe_label, want, shared_letter_bytes + 1));
    length = shared_letter_fold(node, 0x0418, want);
    CHECK(test, !shared_starts_with(node, scene_probe_label, want, length));
    scene_text(scene_probe_label, "a");
    length = shared_letter_fold(node, 0x043E, want);
    CHECK(test, !shared_starts_with(node, scene_probe_label, want, length));
}

CTEST_SUITE("words",
            { "a_bound_tone_is_a_word", a_bound_tone_is_a_word },
            { "a_field_taken_after_tone_and_sign_reads_itself", a_field_taken_after_tone_and_sign_reads_itself },
            { "a_letter_encodes_and_folds_utf8", a_letter_encodes_and_folds_utf8 },
            { "a_reference_reads_the_field_that_was_named_last", a_reference_reads_the_field_that_was_named_last },
            { "a_tone_written_in_the_page_is_its_place", a_tone_written_in_the_page_is_its_place },
            { "each_sign_of_a_row_is_read", each_sign_of_a_row_is_read },
            { "each_word_of_a_row_is_read", each_word_of_a_row_is_read },
            { "rows_with_an_unknown_tone_are_plain", rows_with_an_unknown_tone_are_plain },
            { "starts_with_matches_folded_prefix_and_rejects_bad_lengths", starts_with_matches_folded_prefix_and_rejects_bad_lengths })
