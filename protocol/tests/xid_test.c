#include "ctest/ctest.h"
#include "protocol/src/internal.h"

typedef struct {
    const char *text;
    uint32_t length;
    uint32_t kind;
} Letter;

static const Letter letters[] = {
    {"\xc2\x80", 2, xid_none},      {"\xc2\xa9", 2, xid_none},      {"\xc2\xaa", 2, xid_start},         {"\xc2\xab", 2, xid_none},
    {"\xc2\xb7", 2, xid_continue},  {"\xcc\x80", 2, xid_continue},  {"\xd0\x96", 2, xid_start},         {"\xe4\xb6\xbf", 3, xid_start},
    {"\xe4\xb7\x80", 3, xid_none},  {"\xe4\xb8\x80", 3, xid_start}, {"\xed\x9e\xa3", 3, xid_start},     {"\xed\x9e\xa4", 3, xid_none},
    {"\xf0\x9f\x98\x80", 4, xid_none}, {"\xf0\xa0\x80\x80", 4, xid_start}, {"\xf0\xb2\x8e\xaf", 4, xid_start}, {"\xf0\xb2\x8e\xb0", 4, xid_none},
    {"\xf3\xa0\x84\x80", 4, xid_continue}, {"\xf3\xa0\x87\xaf", 4, xid_continue}, {"\xf3\xa0\x87\xb0", 4, xid_none}, {"\xf4\x8f\xbf\xbf", 4, xid_none},
};

static void letters_at_the_edges_of_runs_have_their_class(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof letters / sizeof letters[0]; i++) {
        uint32_t size = 0;
        CHECK_EQ_U64(test, xid_class((const uint8_t *)letters[i].text, letters[i].length, &size), letters[i].kind);
        CHECK_EQ_U64(test, size, letters[i].length);
    }
}

static void a_name_starts_with_a_letter_and_goes_on_with_marks(ctest_t *test) {
    CHECK(test, xid_identifier((const uint8_t *)"\xd0\xb8\xd0\xbc\xd1\x8f_1", 8));
    CHECK(test, xid_identifier((const uint8_t *)"e\xcc\x81t", 4));
    CHECK(test, !xid_identifier((const uint8_t *)"\xcc\x81t", 3));
    CHECK(test, !xid_identifier((const uint8_t *)"a\xc2\xa9", 3));
}

CTEST_SUITE("xid", {"letters_at_the_edges_of_runs_have_their_class", letters_at_the_edges_of_runs_have_their_class},
            {"a_name_starts_with_a_letter_and_goes_on_with_marks", a_name_starts_with_a_letter_and_goes_on_with_marks})
