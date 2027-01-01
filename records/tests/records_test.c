#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "records/records.h"
#include "sample.h"
#include "walk.h"

static uint64_t stream_words[4096];
static uint64_t copy_words[4096];

static uint8_t *stream_bytes(void) {
    return (uint8_t *)stream_words;
}

static void layout_is_inside(ctest_t *test, const RecordsLayout *layout) {
    CHECK(test, layout->size >= records_header_bytes && layout->size % records_align == 0);
    for (uint32_t i = 0; i < layout->span_count; i++) {
        CHECK(test, layout->spans[i] >= records_header_bytes && layout->spans[i] + records_size_span <= layout->size);
    }
    for (uint32_t i = 0; i < layout->index_count; i++) {
        CHECK(test, layout->indexes[i] + records_size_word <= layout->size && layout->caps[i] > 0);
    }
}

static void every_layout_is_aligned_and_inside(ctest_t *test) {
    for (uint32_t kind = 1; kind < records_kind_count; kind++) {
        layout_is_inside(test, &records_layouts[kind]);
    }
    CHECK(test, records_layout_hash != 0);
}

static void log_append_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, records_kind_log_append, 25);
    CHECK_EQ_U64(test, records_kind_open_url, 26);
    CHECK_EQ_U64(test, records_kind_count, 28);
    CHECK_EQ_U64(test, sizeof(RecordsLogAppend), 48);
    CHECK_EQ_U64(test, offsetof(RecordsLogAppend, lines), 40);
    CHECK_EQ_U64(test, records_log_clear, 1);
}

static void open_url_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(RecordsOpenUrl), 24);
    CHECK_EQ_U64(test, offsetof(RecordsOpenUrl, url), 16);
}

static void answered_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, records_kind_answered, 27);
    CHECK_EQ_U64(test, sizeof(RecordsAnswered), 24);
    CHECK_EQ_U64(test, offsetof(RecordsAnswered, input), 16);
    CHECK(test, records_from_protocol(records_kind_answered) && records_from_protocol(records_kind_log_append));
    CHECK(test, !records_from_protocol(records_kind_open_url) && !records_from_protocol(records_kind_pointer));
}

static void sample_stream_walks_clean(ctest_t *test) {
    uint32_t used = sample_stream(stream_bytes(), sizeof stream_words);
    WalkCounts counts = {0, 0, 0, 0};
    CHECK(test, used > 0);
    CHECK(test, walk_records(stream_bytes(), used, &counts));
    CHECK_EQ_U64(test, counts.records, 19);
    CHECK_EQ_U64(test, counts.programs, 6);
    CHECK_EQ_U64(test, counts.children, 3);
}

static uint32_t first_record(RecordsHeader *header) {
    uint32_t used = sample_stream(stream_bytes(), sizeof stream_words);
    memcpy(header, stream_bytes(), sizeof *header);
    return used;
}

static void check_refuses_broken_headers(ctest_t *test) {
    RecordsHeader header;
    uint32_t used = first_record(&header);
    CHECK_EQ_U64(test, records_check(stream_bytes(), used), header.length);
    CHECK_EQ_U64(test, records_check(stream_bytes(), header.length - 8), 0);
    CHECK_EQ_U64(test, records_check(stream_bytes() + 4, used - 4), 0);
    CHECK_EQ_U64(test, records_check(NULL, used), 0);
    CHECK_EQ_U64(test, records_check(stream_bytes(), 8), 0);
    uint32_t kinds[] = {0, records_kind_count, 0xFFFFFFFF};
    for (uint32_t i = 0; i < 3; i++) {
        memcpy(stream_bytes() + 4, &kinds[i], sizeof kinds[i]);
        CHECK_EQ_U64(test, records_check(stream_bytes(), used), 0);
    }
}

static void check_refuses_bad_lengths(ctest_t *test) {
    RecordsHeader header;
    uint32_t used = first_record(&header);
    uint32_t lengths[] = {0, 8, header.length + 4, header.length + 8, 0xFFFFFFF8u};
    for (uint32_t i = 0; i < 5; i++) {
        memcpy(stream_bytes(), &lengths[i], sizeof lengths[i]);
        CHECK_EQ_U64(test, records_check(stream_bytes(), used), 0);
    }
}

static RecordsSurfaceCreate *fresh_surface(RecordsWriter *writer) {
    records_writer_open(writer, stream_bytes(), sizeof stream_words, 1);
    RecordsSurfaceCreate *create = records_writer_start(writer, records_kind_surface_create, 0);
    create->surface_id = records_writer_tail(writer, "main", 4);
    (void)records_writer_finish(writer);
    return create;
}

static void check_refuses_spans_outside(ctest_t *test) {
    RecordsWriter writer;
    RecordsSurfaceCreate *create = fresh_surface(&writer);
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), writer.used);
    create->surface_id.length = writer.used;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface_id.length = 4;
    create->surface_id.offset = 16;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface_id.offset = 0xFFFFFFFFu;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface_id = (RecordsSpan){5, 0};
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface_id = (RecordsSpan){0, 0};
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), writer.used);
}

static void check_refuses_indexes_past_caps(ctest_t *test) {
    RecordsWriter writer;
    RecordsSurfaceCreate *create = fresh_surface(&writer);
    create->surface = records_cap_surface;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface = RECORDS_NONE;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
    create->surface = records_cap_surface - 1;
    create->catalog = records_cap_catalog;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
}

static void optional_index_takes_none(ctest_t *test) {
    RecordsWriter writer;
    records_writer_open(&writer, stream_bytes(), sizeof stream_words, 1);
    RecordsError *error = records_writer_start(&writer, records_kind_error, 0);
    error->surface = RECORDS_NONE;
    error->component = RECORDS_NONE;
    (void)records_writer_finish(&writer);
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), writer.used);
    error->component = records_cap_component;
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
}

static void spanless_kind_has_no_tail(ctest_t *test) {
    RecordsWriter writer;
    records_writer_open(&writer, stream_bytes(), sizeof stream_words, 1);
    RecordsCommit *commit = records_writer_start(&writer, records_kind_commit, 0);
    CHECK(test, commit != NULL);
    (void)records_writer_tail(&writer, "x", 1);
    CHECK_EQ_U64(test, records_writer_finish(&writer), sizeof(RecordsCommit) + 8);
    CHECK_EQ_U64(test, records_check(stream_bytes(), writer.used), 0);
}

static void writer_numbers_and_pads(ctest_t *test) {
    RecordsWriter writer;
    records_writer_open(&writer, stream_bytes(), sizeof stream_words, 41);
    RecordsCommit *commit = records_writer_start(&writer, records_kind_commit, 9);
    (void)records_writer_finish(&writer);
    RecordsSurfaceCreate *create = records_writer_start(&writer, records_kind_surface_create, 41);
    create->surface_id = records_writer_tail(&writer, "abc", 3);
    CHECK_EQ_U64(test, records_writer_finish(&writer), sizeof(RecordsSurfaceCreate) + 8);
    CHECK_EQ_U64(test, commit->header.sequence, 41);
    CHECK_EQ_U64(test, commit->header.cause, 9);
    CHECK_EQ_U64(test, create->header.sequence, 42);
    CHECK_EQ_U64(test, create->surface_id.offset, sizeof(RecordsSurfaceCreate));
    CHECK(test, memcmp(records_span_bytes(&create->header, create->surface_id), "abc", 3) == 0);
    CHECK_EQ_U64(test, records_check(stream_bytes() + sizeof(RecordsCommit), writer.used - sizeof(RecordsCommit)), create->header.length);
}

static void writer_fails_when_full(ctest_t *test) {
    RecordsWriter writer;
    records_writer_open(&writer, stream_bytes(), sizeof(RecordsSurfaceCreate) + 4, 1);
    CHECK(test, records_writer_start(&writer, records_kind_surface_create, 0) != NULL);
    RecordsSpan span = records_writer_tail(&writer, "abcd", 4);
    CHECK_EQ_U64(test, span.length, 0);
    CHECK_EQ_U64(test, records_writer_finish(&writer), 0);
    CHECK_EQ_U64(test, writer.used, 0);
    CHECK(test, writer.failed);
    CHECK(test, records_writer_start(&writer, records_kind_count, 0) == NULL);
}

static void hello_matches_only_this_layout(ctest_t *test) {
    RecordsHello hello;
    memset(&hello, 0, sizeof hello);
    hello.layout_hash = records_layout_hash;
    hello.version = records_format;
    CHECK(test, records_hello_matches(&hello));
    hello.layout_hash ^= 1;
    CHECK(test, !records_hello_matches(&hello));
}

static void child_reads_are_checked(ctest_t *test) {
    uint32_t list[] = {1, records_cap_component};
    RecordsWriter writer;
    records_writer_open(&writer, stream_bytes(), sizeof stream_words, 1);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->template = RECORDS_NONE;
    children->count = 3;
    children->list = records_writer_tail(&writer, list, sizeof list);
    (void)records_writer_finish(&writer);
    uint32_t component = 0;
    CHECK(test, !records_child(children, 0, &component));
    children->count = 2;
    CHECK(test, records_child(children, 0, &component));
    CHECK_EQ_U64(test, component, 1);
    CHECK(test, !records_child(children, 1, &component));
    CHECK(test, !records_child(children, 2, &component));
}

static void mutate_and_walk(ctest_t *test, uint32_t used, uint32_t position) {
    static const uint8_t values[] = {0x00u, 0x01u, 0x07u, 0x08u, 0x7Fu, 0x80u, 0xFFu};
    for (uint32_t i = 0; i < sizeof values; i++) {
        WalkCounts counts = {0, 0, 0, 0};
        memcpy(copy_words, stream_words, used);
        ((uint8_t *)copy_words)[position] = values[i];
        CHECK(test, walk_records((const uint8_t *)copy_words, used, &counts));
    }
}

static void every_mutated_byte_stays_inside(ctest_t *test) {
    uint32_t used = sample_stream(stream_bytes(), sizeof stream_words);
    for (uint32_t position = 0; position < used; position++) {
        mutate_and_walk(test, used, position);
    }
}

CTEST_SUITE("records",
            {"every_layout_is_aligned_and_inside", every_layout_is_aligned_and_inside},
            {"log_append_layout_is_pinned", log_append_layout_is_pinned},
            {"open_url_layout_is_pinned", open_url_layout_is_pinned},
            {"answered_layout_is_pinned", answered_layout_is_pinned},
            {"sample_stream_walks_clean", sample_stream_walks_clean},
            {"check_refuses_broken_headers", check_refuses_broken_headers},
            {"check_refuses_bad_lengths", check_refuses_bad_lengths},
            {"check_refuses_spans_outside", check_refuses_spans_outside},
            {"check_refuses_indexes_past_caps", check_refuses_indexes_past_caps},
            {"optional_index_takes_none", optional_index_takes_none},
            {"spanless_kind_has_no_tail", spanless_kind_has_no_tail},
            {"writer_numbers_and_pads", writer_numbers_and_pads},
            {"writer_fails_when_full", writer_fails_when_full},
            {"hello_matches_only_this_layout", hello_matches_only_this_layout},
            {"child_reads_are_checked", child_reads_are_checked},
            {"every_mutated_byte_stays_inside", every_mutated_byte_stays_inside})
