#include "ctest/ctest.h"
#include "text/layout/layout.h"

enum {
    latin_e_acute = 0xE9,
    cyrillic_ya = 0x042F,
    greek_omega = 0x03A9,
    emoji_grin = 0x1F600
};

static void truncated_sequence_at_end_is_one_replacement(ctest_t *test) {
    const uint8_t bytes[] = {'A', 0xE2, 0x82};
    struct text_span span = {bytes, sizeof bytes};
    uint32_t offset = 0;
    CHECK_EQ_U64(test, text_decode(span, &offset), 'A');
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, offset, sizeof bytes);
}

static void invalid_sequences_are_replaced_once(ctest_t *test) {
    const uint8_t bytes[] = {'A', 0xC0, 0xAF, 'B', 0xED, 0xA0, 0x80, 'C', 0xF4, 0x90, 0x80, 0x80, 'D'};
    struct text_span span = {bytes, sizeof bytes};
    uint32_t offset = 0;
    CHECK_EQ_U64(test, text_decode(span, &offset), 'A');
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, text_decode(span, &offset), 'B');
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, text_decode(span, &offset), 'C');
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, text_decode(span, &offset), 'D');
    CHECK_EQ_U64(test, offset, sizeof bytes);
}

static void valid_multibyte_text_decodes(ctest_t *test) {
    const uint8_t bytes[] = {0xC3, 0xA9, 0xD0, 0xAF, 0xCE, 0xA9, 0xF0, 0x9F, 0x98, 0x80};
    struct text_span span = {bytes, sizeof bytes};
    uint32_t offset = 0;
    CHECK_EQ_U64(test, text_decode(span, &offset), latin_e_acute);
    CHECK_EQ_U64(test, text_decode(span, &offset), cyrillic_ya);
    CHECK_EQ_U64(test, text_decode(span, &offset), greek_omega);
    CHECK_EQ_U64(test, text_decode(span, &offset), emoji_grin);
    CHECK_EQ_U64(test, offset, sizeof bytes);
}

CTEST_SUITE("decode",
            { "truncated_sequence_at_end_is_one_replacement", truncated_sequence_at_end_is_one_replacement },
            { "invalid_sequences_are_replaced_once", invalid_sequences_are_replaced_once },
            { "valid_multibyte_text_decodes", valid_multibyte_text_decodes })
