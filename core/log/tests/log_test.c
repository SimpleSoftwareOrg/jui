#include <stdbool.h>
#include <string.h>

#include "core/log/log.h"
#include "ctest/ctest.h"

enum {
    log_surface = 2,
    log_component = 7,
    buffer_bytes = 4096,
    long_extra = 44,
    wide_bytes = 250,
    wide_extra = 8,
    alphabet = 26,
    number_digits = 6,
    batch_lines = 500,
    thousand = 1000,
    million = 1000000,
    decimal = 10
};

_Static_assert((jui_log_line_cap + 1) * number_digits <= jui_log_text_bytes, "numbered lines are held by the line cap");

typedef struct {
    uint32_t component;
    uint32_t count;
    uint32_t flags;
    uint32_t dropped;
} Head;

static JuiLogs logs;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static uint8_t line[jui_log_line_bytes + long_extra + 1];
static uint8_t batch[batch_lines * (number_digits + 1)];

static JuiLogStatus append(const Head *head, const void *bytes, uint32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, 1);
    RecordsLogAppend *record = records_writer_start(&writer, records_kind_log_append, 0);
    record->surface = log_surface;
    record->component = head->component;
    record->count = head->count;
    record->flags = head->flags;
    record->dropped = head->dropped;
    record->lines = records_writer_tail(&writer, bytes, length);
    (void)records_writer_finish(&writer);
    return jui_log_append(&logs, record);
}

static JuiLogStatus plain(const void *bytes, uint32_t length, uint32_t count) {
    Head head = {log_component, count, 0, 0};
    return append(&head, bytes, length);
}

static const JuiLog *the_log(void) {
    return jui_log_find(&logs, log_surface, log_component);
}

static uint32_t kept(void) {
    return the_log() != 0 ? the_log()->count : UINT32_MAX;
}

static uint32_t dropped(void) {
    return the_log() != 0 ? the_log()->dropped : UINT32_MAX;
}

static bool line_is(uint32_t index, const char *text) {
    JuiBytes bytes = jui_log_line(the_log(), index);
    return bytes.length == strlen(text) && (bytes.length == 0 || memcmp(bytes.bytes, text, bytes.length) == 0);
}

static void wide_lines(uint32_t first, uint32_t count) {
    for (uint32_t number = first; number < first + count; number++) {
        memset(line, 'a' + number % alphabet, wide_bytes);
        line[wide_bytes] = 0;
        (void)plain(line, wide_bytes + 1, 1);
    }
}

static void lines_come_back_in_order(ctest_t *test) {
    jui_log_init(&logs);
    CHECK_EQ_U64(test, plain("one\0two", sizeof "one\0two", 2), jui_log_ok);
    CHECK_EQ_U64(test, kept(), 2);
    CHECK_EQ_U64(test, dropped(), 0);
    CHECK(test, line_is(0, "one") && line_is(1, "two") && line_is(2, ""));
}

static void a_wrong_count_is_malformed(ctest_t *test) {
    jui_log_init(&logs);
    CHECK_EQ_U64(test, plain("one\0two", sizeof "one\0two", 3), jui_log_malformed);
    CHECK_EQ_U64(test, plain("one", 3, 0), jui_log_malformed);
    CHECK_EQ_U64(test, plain("", 0, 1), jui_log_malformed);
    CHECK(test, the_log() == 0);
}

static void an_empty_append_is_ok(ctest_t *test) {
    jui_log_init(&logs);
    CHECK_EQ_U64(test, plain("", 0, 0), jui_log_ok);
    CHECK_EQ_U64(test, kept(), 0);
}

static void control_bytes_become_spaces(ctest_t *test) {
    jui_log_init(&logs);
    CHECK_EQ_U64(test, plain("a\tb\x1b[0m\x7f", sizeof "a\tb\x1b[0m\x7f", 1), jui_log_ok);
    CHECK(test, line_is(0, "a b [0m "));
}

static void a_long_line_is_cut_with_an_ellipsis(ctest_t *test) {
    jui_log_init(&logs);
    memset(line, 'x', jui_log_line_bytes + long_extra);
    line[jui_log_line_bytes + long_extra] = 0;
    CHECK_EQ_U64(test, plain(line, jui_log_line_bytes + long_extra + 1, 1), jui_log_ok);
    JuiBytes cut = jui_log_line(the_log(), 0);
    CHECK_EQ_U64(test, cut.length, jui_log_line_bytes);
    CHECK(test, cut.length == jui_log_line_bytes && memcmp(cut.bytes + jui_log_line_bytes - 3, "\xe2\x80\xa6", 3) == 0);
    CHECK(test, cut.length > 0 && cut.bytes[0] == 'x');
}

static void the_cut_keeps_whole_code_points(ctest_t *test) {
    uint32_t start = jui_log_line_bytes - 4;
    jui_log_init(&logs);
    memset(line, 'x', start);
    for (uint32_t i = 0; i < 3; i++) {
        line[start + 2 * i] = 0xc3;
        line[start + 2 * i + 1] = 0xa9;
    }
    line[start + 6] = 0;
    CHECK_EQ_U64(test, plain(line, start + 7, 1), jui_log_ok);
    JuiBytes cut = jui_log_line(the_log(), 0);
    CHECK_EQ_U64(test, cut.length, jui_log_line_bytes - 1);
    CHECK(test, cut.length == jui_log_line_bytes - 1 && cut.bytes[start - 1] == 'x' && cut.bytes[start] == 0xe2);
}

static void the_line_cap_evicts_the_oldest(ctest_t *test) {
    jui_log_init(&logs);
    (void)plain("first", sizeof "first", 1);
    for (uint32_t i = 1; i < jui_log_line_cap; i++) {
        (void)plain("a", sizeof "a", 1);
    }
    CHECK_EQ_U64(test, plain("last", sizeof "last", 1), jui_log_ok);
    CHECK_EQ_U64(test, kept(), jui_log_line_cap);
    CHECK_EQ_U64(test, dropped(), 1);
    CHECK(test, line_is(0, "a") && line_is(jui_log_line_cap - 1, "last"));
}

static void the_text_ring_wraps_and_evicts_the_oldest(ctest_t *test) {
    uint32_t fit = jui_log_text_bytes / wide_bytes;
    jui_log_init(&logs);
    wide_lines(0, fit + wide_extra);
    CHECK_EQ_U64(test, kept(), fit);
    CHECK_EQ_U64(test, dropped(), wide_extra);
    JuiBytes oldest = jui_log_line(the_log(), 0);
    JuiBytes newest = jui_log_line(the_log(), fit - 1);
    CHECK(test, oldest.length == wide_bytes && oldest.bytes[0] == 'a' + wide_extra % alphabet);
    CHECK(test, newest.length == wide_bytes && newest.bytes[wide_bytes - 1] == 'a' + (fit + wide_extra - 1) % alphabet);
}

static void a_wrap_evicts_the_lines_after_the_head(ctest_t *test) {
    uint32_t fit = jui_log_text_bytes / wide_bytes;
    uint32_t spare = jui_log_text_bytes - fit * wide_bytes;
    jui_log_init(&logs);
    wide_lines(0, fit);
    memset(line, 'z', spare);
    line[spare] = 0;
    CHECK_EQ_U64(test, plain(line, spare + 1, 1), jui_log_ok);
    wide_lines(fit, fit);
    CHECK_EQ_U64(test, kept(), fit + 1);
    CHECK_EQ_U64(test, dropped(), fit);
    wide_lines(fit + fit, 1);
    CHECK_EQ_U64(test, kept(), fit);
    CHECK_EQ_U64(test, dropped(), fit + 2);
    CHECK(test, jui_log_line(the_log(), 0).length == wide_bytes && jui_log_line(the_log(), 0).bytes[0] == 'a' + (fit + 1) % alphabet);
}

static void clear_starts_over(ctest_t *test) {
    Head head = {log_component, 1, records_log_clear, 5};
    jui_log_init(&logs);
    (void)plain("a\0b", sizeof "a\0b", 2);
    CHECK_EQ_U64(test, append(&head, "x", sizeof "x"), jui_log_ok);
    CHECK_EQ_U64(test, kept(), 1);
    CHECK_EQ_U64(test, dropped(), 5);
    CHECK(test, line_is(0, "x"));
}

static void dropped_saturates(ctest_t *test) {
    Head start = {log_component, 0, records_log_clear, UINT32_MAX - 1};
    Head more = {log_component, 0, 0, 5};
    jui_log_init(&logs);
    CHECK_EQ_U64(test, append(&start, "", 0), jui_log_ok);
    CHECK_EQ_U64(test, append(&more, "", 0), jui_log_ok);
    CHECK_EQ_U64(test, dropped(), UINT32_MAX);
}

static void a_log_past_the_cap_is_full(ctest_t *test) {
    Head extra = {log_component + jui_log_cap, 1, 0, 0};
    jui_log_init(&logs);
    for (uint32_t i = 0; i < jui_log_cap; i++) {
        Head head = {log_component + i, 1, 0, 0};
        CHECK_EQ_U64(test, append(&head, "a", sizeof "a"), jui_log_ok);
    }
    CHECK_EQ_U64(test, append(&extra, "a", sizeof "a"), jui_log_full);
}

static void forget_frees_the_surface_logs(ctest_t *test) {
    Head other = {log_component + jui_log_cap, 1, 0, 0};
    jui_log_init(&logs);
    (void)plain("a", sizeof "a", 1);
    jui_log_forget(&logs, log_surface + 1);
    CHECK(test, the_log() != 0);
    jui_log_forget(&logs, log_surface);
    CHECK(test, the_log() == 0);
    CHECK_EQ_U64(test, append(&other, "b", sizeof "b"), jui_log_ok);
}

static void an_empty_line_keeps_a_row(ctest_t *test) {
    jui_log_init(&logs);
    CHECK_EQ_U64(test, plain("", 1, 1), jui_log_ok);
    CHECK_EQ_U64(test, plain("b", sizeof "b", 1), jui_log_ok);
    CHECK_EQ_U64(test, kept(), 2);
    CHECK(test, line_is(0, "") && line_is(1, "b"));
}

static void counters_follow_appends_and_evictions(ctest_t *test) {
    Head clear = {log_component, 1, records_log_clear, 0};
    jui_log_init(&logs);
    for (uint32_t i = 0; i < jui_log_line_cap + 3; i++) {
        (void)plain("a", sizeof "a", 1);
    }
    JuiLogCounts counts = jui_log_counts(the_log());
    CHECK_EQ_U64(test, counts.kept, jui_log_line_cap);
    CHECK_EQ_U64(test, counts.appended, jui_log_line_cap + 3);
    CHECK_EQ_U64(test, counts.evicted, 3);
    CHECK_EQ_U64(test, counts.used_bytes, jui_log_line_cap);
    CHECK_EQ_U64(test, append(&clear, "xy", sizeof "xy"), jui_log_ok);
    counts = jui_log_counts(the_log());
    CHECK_EQ_U64(test, counts.kept, 1);
    CHECK_EQ_U64(test, counts.appended, 1);
    CHECK_EQ_U64(test, counts.evicted, 0);
    CHECK_EQ_U64(test, counts.used_bytes, 2);
    counts = jui_log_counts(0);
    CHECK_EQ_U64(test, counts.kept + counts.appended + counts.evicted + counts.used_bytes, 0);
}

static void put_number(uint8_t *out, uint32_t value) {
    for (uint32_t i = number_digits; i > 0; i--) {
        out[i - 1] = (uint8_t)('0' + value % decimal);
        value /= decimal;
    }
}

static void append_numbers(uint32_t first, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        put_number(batch + i * (number_digits + 1), first + i);
        batch[i * (number_digits + 1) + number_digits] = 0;
    }
    (void)plain(batch, count * (number_digits + 1), count);
}

static bool number_is(uint32_t index, uint32_t value) {
    uint8_t want[number_digits];
    JuiBytes got = jui_log_line(the_log(), index);
    put_number(want, value);
    return got.length == number_digits && memcmp(got.bytes, want, number_digits) == 0;
}

static void a_million_lines_stay_in_the_rings(ctest_t *test) {
    uint32_t small = thousand < jui_log_line_cap ? thousand : jui_log_line_cap;
    jui_log_init(&logs);
    for (uint32_t first = 0; first < thousand; first += batch_lines) {
        append_numbers(first, batch_lines);
    }
    JuiLogCounts early = jui_log_counts(the_log());
    CHECK_EQ_U64(test, early.kept, small);
    CHECK_EQ_U64(test, early.used_bytes, small * number_digits);
    CHECK_EQ_U64(test, early.evicted, thousand - small);
    for (uint32_t first = thousand; first < million; first += batch_lines) {
        append_numbers(first, batch_lines);
    }
    JuiLogCounts late = jui_log_counts(the_log());
    CHECK_EQ_U64(test, late.kept, jui_log_line_cap);
    CHECK_EQ_U64(test, late.used_bytes, jui_log_line_cap * number_digits);
    CHECK(test, late.used_bytes <= jui_log_text_bytes);
    CHECK_EQ_U64(test, late.appended, million);
    CHECK_EQ_U64(test, late.evicted, million - jui_log_line_cap);
    CHECK(test, number_is(0, million - jui_log_line_cap) && number_is(jui_log_line_cap - 1, million - 1));
    CHECK(test, jui_log_line_cap > thousand || late.used_bytes == early.used_bytes);
}

CTEST_SUITE("log", {"lines_come_back_in_order", lines_come_back_in_order}, {"a_wrong_count_is_malformed", a_wrong_count_is_malformed},
            {"an_empty_append_is_ok", an_empty_append_is_ok}, {"control_bytes_become_spaces", control_bytes_become_spaces},
            {"a_long_line_is_cut_with_an_ellipsis", a_long_line_is_cut_with_an_ellipsis},
            {"the_cut_keeps_whole_code_points", the_cut_keeps_whole_code_points},
            {"the_line_cap_evicts_the_oldest", the_line_cap_evicts_the_oldest},
            {"the_text_ring_wraps_and_evicts_the_oldest", the_text_ring_wraps_and_evicts_the_oldest},
            {"a_wrap_evicts_the_lines_after_the_head", a_wrap_evicts_the_lines_after_the_head}, {"clear_starts_over", clear_starts_over},
            {"dropped_saturates", dropped_saturates}, {"a_log_past_the_cap_is_full", a_log_past_the_cap_is_full},
            {"forget_frees_the_surface_logs", forget_frees_the_surface_logs}, {"an_empty_line_keeps_a_row", an_empty_line_keeps_a_row},
            {"counters_follow_appends_and_evictions", counters_follow_appends_and_evictions},
            {"a_million_lines_stay_in_the_rings", a_million_lines_stay_in_the_rings})
