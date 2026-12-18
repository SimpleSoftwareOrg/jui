#include <string.h>

#include "ctest/ctest.h"
#include "events.h"
#include "protocol/json/json.h"

static EventLog whole;
static EventLog other;
static uint8_t big[20000];

static void expect(ctest_t *test, const char *input, const char *expected) {
    events_text(input, &whole);
    CHECK_EQ_MEM(test, whole.bytes, whole.used, expected, strlen(expected));
}

static void every_split_agrees(ctest_t *test, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    const uint8_t *input = (const uint8_t *)text;
    events_run(&(EventInput){input, length}, 0, 0, &whole);
    for (uint32_t split = 0; split <= length; split++) {
        events_run(&(EventInput){input, length}, split, 0, &other);
        CHECK(test, events_same(&whole, &other));
    }
    for (uint32_t piece = 1; piece < 4; piece++) {
        events_run(&(EventInput){input, length}, 0, piece, &other);
        CHECK(test, events_same(&whole, &other));
    }
}

static void objects_arrays_and_literals(ctest_t *test) {
    expect(test, "{\"a\":[1,true,false,null,\"x\"],\"b\":{}}\n",
           "A0:|B0:|F0:a|D0:|H0:1|I0:|J0:|K0:|G0:x|E0:|F0:b|B0:|C0:|C0:|L0:|");
    expect(test, " [ ] \"s\" 7", "A0:|D0:|E0:|L0:|A0:|G0:s|L0:|A0:|H0:7|L0:|");
    expect(test, "[] []", "A0:|D0:|E0:|L0:|A0:|D0:|E0:|L0:|");
}

static void chunk_boundaries_never_matter(ctest_t *test) {
    every_split_agrees(test, "{\"key\":\"va\\u00e9l\\n\",\"n\":-12.5e+3,\"l\":[true,false,null]}\n{\"x\":1}");
    every_split_agrees(test, "{\"a\":\"\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\",\"b\":\"\\ud83d\\ude00\"}\n");
    every_split_agrees(test, "{\"a\":tru}\n{\"b\":0}\n{bad\n[1,2]\n\"\\x\"\n12");
    every_split_agrees(test, "[\"\xc3\x28\"]\n{\"a\":\"\\udc00\"}\n[1.]\n[01]\n{\"a\":1}");
    every_split_agrees(test, "  \n\n{\"deep\":[[[[{}]]]],\"e\":1E-2}  {\"f\":0.0}");
}

static void numbers_follow_the_grammar(ctest_t *test) {
    expect(test, "[-0,0.5,1e5,2E+3,3e-2]", "A0:|D0:|H0:-0|H0:0.5|H0:1e5|H0:2E+3|H0:3e-2|E0:|L0:|");
    expect(test, "[1.]", "A0:|D0:|M1:|");
    expect(test, "[-]\n[1e]\n[1e+]\n[.5]", "A0:|D0:|M1:|A0:|D0:|M1:|A0:|D0:|M1:|A0:|D0:|M1:|");
    expect(test, "[01]", "A0:|D0:|H0:0|M1:|");
    expect(test, "01", "A0:|H0:0|L0:|A0:|H0:1|L0:|");
    expect(test, "-", "A0:|M1:|");
}

static void utf8_is_checked(ctest_t *test) {
    expect(test, "\"\xc3\xa9\"", "A0:|G0:\xc3\xa9|L0:|");
    expect(test, "\"\xc0\x80\"", "A0:|M5:|");
    expect(test, "\"\xed\xa0\x80\"", "A0:|M5:|");
    expect(test, "\"\xf5\x80\x80\x80\"", "A0:|M5:|");
    expect(test, "\"\xe0\x80\x80\"", "A0:|M5:|");
    expect(test, "\"\xf4\x90\x80\x80\"", "A0:|M5:|");
    expect(test, "\"\xf0\x9f\x98\x80\"", "A0:|G0:\xf0\x9f\x98\x80|L0:|");
    expect(test, "\"a\x01\"", "A0:|M1:|");
}

static void escapes_decode(ctest_t *test) {
    expect(test, "\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"", "A0:|G0:\"\\/\b\f\n\r\t|L0:|");
    expect(test, "\"\\u0041\\u00E9\\u20ac\"", "A0:|G0:A\xc3\xa9\xe2\x82\xac|L0:|");
    expect(test, "\"\\ud83d\\ude00\"", "A0:|G0:\xf0\x9f\x98\x80|L0:|");
    expect(test, "\"\\ude00\"", "A0:|M6:|");
    expect(test, "\"\\ud83dx\"", "A0:|M6:|");
    expect(test, "\"\\ud83d\\u0041\"", "A0:|M6:|");
    expect(test, "\"\\q\"", "A0:|M6:|");
    expect(test, "\"\\u00g0\"", "A0:|M6:|");
}

static void resync_after_errors(ctest_t *test) {
    expect(test, "{\"a\":x,\"b\":[}\n{\"c\":2}\n", "A0:|B0:|F0:a|M1:|A0:|B0:|F0:c|H0:2|C0:|L0:|");
    expect(test, "}\n[]", "A0:|M1:|A0:|D0:|E0:|L0:|");
    expect(test, "[1 2]\n[3]", "A0:|D0:|H0:1|M1:|A0:|D0:|H0:3|E0:|L0:|");
    expect(test, "{\"a\" 1}\n{1:2}\n{\"a\":1,}", "A0:|B0:|F0:a|M1:|A0:|B0:|M1:|A0:|B0:|F0:a|H0:1|M1:|");
}

static void end_of_input_finishes(ctest_t *test) {
    expect(test, "12", "A0:|H0:12|L0:|");
    expect(test, "{\"a\":", "A0:|B0:|F0:a|M7:|");
    expect(test, "\"open", "A0:|M7:|");
    expect(test, "1e", "A0:|M1:|");
    expect(test, "{\"a\":x\n", "A0:|B0:|F0:a|M1:|");
}

static void depth_cap_holds(ctest_t *test) {
    memset(big, '[', json_depth_cap);
    memset(big + json_depth_cap, ']', json_depth_cap);
    events_run(&(EventInput){big, 2 * json_depth_cap}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.errors, 0);
    CHECK_EQ_U64(test, whole.count, 2 + 2 * json_depth_cap);
    memset(big, '[', json_depth_cap + 1);
    events_run(&(EventInput){big, json_depth_cap + 1}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.errors, 1);
    CHECK_EQ_U64(test, whole.bytes[whole.used - 4], '@' + json_event_error);
    CHECK_EQ_U64(test, whole.bytes[whole.used - 3], '0' + json_error_depth);
}

static void string_cap_holds(ctest_t *test) {
    big[0] = '"';
    memset(big + 1, 'a', json_string_cap);
    big[json_string_cap + 1] = '"';
    events_run(&(EventInput){big, json_string_cap + 2}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.errors, 0);
    big[json_string_cap + 1] = '\\';
    big[json_string_cap + 2] = 'n';
    big[json_string_cap + 3] = '"';
    events_run(&(EventInput){big, json_string_cap + 4}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.bytes[whole.used - 3], '0' + json_error_string);
    memset(big + 1, 'a', json_string_cap + 1);
    big[json_string_cap + 2] = '"';
    events_run(&(EventInput){big, json_string_cap + 3}, 0, 7, &other);
    CHECK_EQ_U64(test, other.bytes[other.used - 3], '0' + json_error_string);
}

static void number_cap_holds(ctest_t *test) {
    memset(big, '7', json_number_cap);
    events_run(&(EventInput){big, json_number_cap}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.errors, 0);
    memset(big, '7', json_number_cap + 1);
    events_run(&(EventInput){big, json_number_cap + 1}, 0, 0, &whole);
    CHECK_EQ_U64(test, whole.bytes[whole.used - 3], '0' + json_error_number);
}

static uint32_t feed_all(JsonTokenizer *tokenizer, const char *text) {
    const uint8_t *bytes = (const uint8_t *)text;
    uint32_t length = (uint32_t)strlen(text);
    uint32_t place = 0;
    JsonEvent event;
    do {
        place += json_next(tokenizer, bytes + place, length - place, &event);
    } while (event.kind != json_event_none);
    return place;
}

static void idle_between_documents(ctest_t *test) {
    static JsonTokenizer tokenizer;
    json_open(&tokenizer);
    CHECK(test, json_idle(&tokenizer));
    CHECK_EQ_U64(test, feed_all(&tokenizer, "{\"a\":[1,"), 8);
    CHECK(test, !json_idle(&tokenizer));
    CHECK_EQ_U64(test, feed_all(&tokenizer, "2]}\n"), 4);
    CHECK(test, json_idle(&tokenizer));
    feed_all(&tokenizer, "{\"s\":\"x");
    CHECK(test, !json_idle(&tokenizer));
    feed_all(&tokenizer, "\"}");
    CHECK(test, json_idle(&tokenizer));
    feed_all(&tokenizer, "{bad");
    CHECK(test, !json_idle(&tokenizer));
    feed_all(&tokenizer, " more\n");
    CHECK(test, json_idle(&tokenizer));
}

CTEST_SUITE("json",
            {"objects_arrays_and_literals", objects_arrays_and_literals},
            {"chunk_boundaries_never_matter", chunk_boundaries_never_matter},
            {"numbers_follow_the_grammar", numbers_follow_the_grammar},
            {"utf8_is_checked", utf8_is_checked},
            {"escapes_decode", escapes_decode},
            {"resync_after_errors", resync_after_errors},
            {"end_of_input_finishes", end_of_input_finishes},
            {"depth_cap_holds", depth_cap_holds},
            {"string_cap_holds", string_cap_holds},
            {"number_cap_holds", number_cap_holds},
            {"idle_between_documents", idle_between_documents})
