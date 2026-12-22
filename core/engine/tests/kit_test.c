#include "ctest/ctest.h"
#include "kit.h"

static const uint8_t deposit[] = {'D', 'e', 'p', 'o', 's', 'i', 't'};

static void an_empty_note_is_the_empty_text(ctest_t *test) {
    JuiBytes empty = {0, 0};
    CHECK(test, kit_text_is(empty, ""));
    CHECK(test, !kit_text_is(empty, "Deposit"));
}

static void a_note_is_only_its_own_text(ctest_t *test) {
    JuiBytes note = {deposit, sizeof deposit};
    CHECK(test, kit_text_is(note, "Deposit"));
    CHECK(test, !kit_text_is(note, ""));
    CHECK(test, !kit_text_is(note, "Deposits"));
    CHECK(test, !kit_text_is(note, "Withdraw"));
}

CTEST_SUITE("kit",
           { "an_empty_note_is_the_empty_text", an_empty_note_is_the_empty_text },
           { "a_note_is_only_its_own_text", a_note_is_only_its_own_text })
