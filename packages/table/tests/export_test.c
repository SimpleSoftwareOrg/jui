#include "ctest/ctest.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    table_slot = 1,
    buffer_bytes = 256,
    export_bytes = 12288,
    wide_bytes = 1280,
    cell_cap = 320,
    resume_evals_over_idle = 44
};

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t wide_buffer[wide_bytes];
static char cell_text[cell_cap];
static uint8_t exported[export_bytes];
static uint8_t expected[export_bytes];
static RecordsProgramWriter program_writer;

static JuiApplyStatus apply_wide(RecordsWriter *writer, uint8_t *wide) {
    JuiBytes bytes = {wide, records_writer_finish(writer) > 0 ? writer->used : 0};
    return jui_engine_apply(&engine, bytes);
}

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = table_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, table_id, (uint32_t)strlen(table_id));
    apply_wide(&writer, buffer);
}

static void add_surface(void) {
    RecordsWriter writer;
    announce(table_package()->catalog_hash);
    (void)jui_engine_register(&engine, table_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = table_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_wide(&writer, buffer);
}

static void add_node(uint32_t slot, uint32_t type, const char *name, uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = table_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply_wide(&writer, buffer);
}

static void add_text(uint32_t slot, uint32_t key, const char *text, uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply_wide(&writer, buffer);
}

static void add_child(uint32_t parent, uint32_t child, uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsChildren *record = records_writer_start(&writer, records_kind_children, 0);
    record->surface = 0;
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, &child, sizeof child);
    apply_wide(&writer, buffer);
}

static void open_rows_array(uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, wide_buffer, sizeof wide_buffer, seq);
    RecordsDataWrite *array = records_writer_start(&writer, records_kind_data_write, 0);
    array->surface = 0;
    array->value = records_value_array;
    array->path = records_writer_tail(&writer, "/rows", 5);
    apply_wide(&writer, wide_buffer);
}

static void write_row_text(uint32_t row_index, const char *text, uint32_t length, uint32_t seq) {
    char path[32];
    uint32_t used = 6;
    memcpy(path, "/rows/", 6);
    if (row_index >= 10) {
        path[used++] = (char)('0' + row_index / 10);
    }
    path[used++] = (char)('0' + row_index % 10);
    memcpy(path + used, "/text", 5);
    used += 5;
    RecordsWriter writer;
    records_writer_open(&writer, wide_buffer, sizeof wide_buffer, seq);
    RecordsDataWrite *row = records_writer_start(&writer, records_kind_data_write, 0);
    row->surface = 0;
    row->value = records_value_string;
    row->path = records_writer_tail(&writer, path, used);
    row->text = records_writer_tail(&writer, text, length);
    apply_wide(&writer, wide_buffer);
}

static void bind_rows(void) {
    uint8_t program[64];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)"/rows", 5);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, 12);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = 0;
    record->key = 0;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    apply_wide(&writer, buffer);
}

static JuiApplyStatus write_action_program(uint8_t *program, uint32_t length, uint32_t key, uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, wide_buffer, sizeof wide_buffer, seq);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = 0;
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    return apply_wide(&writer, wide_buffer);
}

static JuiApplyStatus add_export_named(const char *file_name, uint32_t key, uint32_t seq) {
    uint8_t program[384];
    uint32_t pairs = file_name != 0 ? 2 : 1;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"grid", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"root", 4);
    if (file_name != 0) {
        records_program_text(&program_writer, records_op_string, (const uint8_t *)"fileName", 8);
        records_program_text(&program_writer, records_op_string, (const uint8_t *)file_name, (uint32_t)strlen(file_name));
    }
    records_program_emit(&program_writer, records_op_object, pairs, 0);
    records_program_text(&program_writer, records_op_call, (const uint8_t *)"exportCsv", 9);
    records_program_resolve(&program_writer, table_slot, RECORDS_NONE);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    return write_action_program(program, length, key, seq);
}

static JuiApplyStatus add_export_action(void) {
    return add_export_named("out", 5, 13);
}

static void setup_export_grid(void) {
    add_surface();
    add_node(0, 0, "root", 3);
    add_node(1, 1, "col", 4);
    add_text(1, 0, "text", 5);
    add_child(0, 1, 6);
    open_rows_array(10);
}

static bool has_csv_special(const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (text[i] == ',' || text[i] == '"' || text[i] == '\r' || text[i] == '\n') {
            return true;
        }
    }
    return false;
}

static uint32_t append_csv_line(uint8_t *out, uint32_t used, const char *text, uint32_t length) {
    bool quoted = has_csv_special(text, length);
    if (quoted) {
        out[used++] = '"';
    }
    for (uint32_t i = 0; i < length; i++) {
        if (quoted && text[i] == '"') {
            out[used++] = '"';
        }
        out[used++] = (uint8_t)text[i];
    }
    if (quoted) {
        out[used++] = '"';
    }
    out[used++] = '\r';
    out[used++] = '\n';
    return used;
}

static void fill_non_repeating(char *out, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        out[i] = (char)('a' + (i + i / 26) % 26);
    }
}

static uint32_t add_plain_boundary_rows(uint32_t exp) {
    fill_non_repeating(cell_text, 300);
    write_row_text(0, cell_text, 300, 20);
    exp = append_csv_line(expected, exp, cell_text, 300);
    fill_non_repeating(cell_text, 256);
    write_row_text(1, cell_text, 256, 21);
    exp = append_csv_line(expected, exp, cell_text, 256);
    memset(cell_text, 'u', 260);
    memcpy(cell_text + 127, "\xe2\x82\xac", 3);
    memcpy(cell_text + 239, "\xe2\x82\xac", 3);
    write_row_text(2, cell_text, 260, 22);
    return append_csv_line(expected, exp, cell_text, 260);
}

static uint32_t add_quoted_boundary_rows(uint32_t exp) {
    memset(cell_text, 'q', 200);
    cell_text[140] = '"';
    write_row_text(3, cell_text, 200, 23);
    exp = append_csv_line(expected, exp, cell_text, 200);
    memset(cell_text, 'c', 201);
    cell_text[0] = ',';
    write_row_text(4, cell_text, 201, 24);
    exp = append_csv_line(expected, exp, cell_text, 201);
    write_row_text(5, "", 0, 25);
    return append_csv_line(expected, exp, "", 0);
}

static uint32_t measure_filter_evals(const char *filter) {
    add_surface();
    add_node(0, 0, "root", 3);
    add_text(0, 3, filter, 4);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t before = engine.frame.text_evals;
    (void)table_package()->components[0].measure(0, sdk_size(400, 300));
    return engine.frame.text_evals - before;
}

static void grid_filter_evals_do_not_grow_with_length(ctest_t *test) {
    static const char sample[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    uint32_t short_evals = measure_filter_evals("a");
    uint32_t long_evals = measure_filter_evals(sample);
    CHECK(test, engine.frame.nodes > 0);
    CHECK_EQ_U64(test, long_evals, short_evals);
}

static void export_matches_exact_bytes_across_boundaries(ctest_t *test) {
    setup_export_grid();
    uint32_t exp = append_csv_line(expected, 0, "text", 4);
    exp = add_plain_boundary_rows(exp);
    exp = add_quoted_boundary_rows(exp);
    bind_rows();
    CHECK_EQ_U64(test, add_export_action(), jui_apply_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)sdk_action(0, 5);
    JuiSaveChunk chunk = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, chunk.flags, jui_save_begun | jui_save_ended);
    CHECK_EQ_U64(test, chunk.bytes.length, exp);
    CHECK_EQ_U64(test, memcmp(chunk.bytes.bytes, expected, exp), 0);
}

static uint32_t collect_save_chunk(uint32_t used, uint32_t *flags_out) {
    JuiSaveChunk chunk = jui_engine_save_take(&engine);
    memcpy(exported + used, chunk.bytes.bytes, chunk.bytes.length);
    *flags_out = chunk.flags;
    return used + chunk.bytes.length;
}

static uint32_t setup_resumable_export(void) {
    setup_export_grid();
    uint32_t exp = append_csv_line(expected, 0, "text", 4);
    fill_non_repeating(cell_text, 300);
    for (uint32_t i = 0; i < 30; i++) {
        write_row_text(i, cell_text, 300, 20 + i);
        exp = append_csv_line(expected, exp, cell_text, 300);
    }
    bind_rows();
    return exp;
}

static void export_resumes_after_save_fills_without_byte_loop(ctest_t *test) {
    uint32_t expected_length = setup_resumable_export();
    CHECK_EQ_U64(test, add_export_action(), jui_apply_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)sdk_action(0, 5);
    CHECK(test, engine.calls.save.open);
    uint32_t flags = 0;
    uint32_t used = collect_save_chunk(0, &flags);
    uint32_t before_resume = engine.frame.text_evals;
    table_package()->components[0].paint(0, sdk_point(0, 0), sdk_size(400, 300));
    uint32_t resume_evals = engine.frame.text_evals - before_resume;
    used = collect_save_chunk(used, &flags);
    uint32_t before_idle = engine.frame.text_evals;
    table_package()->components[0].paint(0, sdk_point(0, 0), sdk_size(400, 300));
    uint32_t idle_evals = engine.frame.text_evals - before_idle;
    CHECK_EQ_U64(test, flags, jui_save_ended);
    CHECK_EQ_U64(test, used, expected_length);
    CHECK_EQ_U64(test, memcmp(exported, expected, expected_length), 0);
    CHECK_EQ_U64(test, resume_evals, idle_evals + resume_evals_over_idle);
}

static uint32_t setup_single_row_export(void) {
    setup_export_grid();
    uint32_t exp = append_csv_line(expected, 0, "text", 4);
    write_row_text(0, "alpha", 5, 20);
    exp = append_csv_line(expected, exp, "alpha", 5);
    bind_rows();
    return exp;
}

static void check_export_name(ctest_t *test, const char *given, const char *want, uint32_t exp) {
    static uint32_t next_seq = 100;
    CHECK_EQ_U64(test, add_export_named(given, 5, next_seq++), jui_apply_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)sdk_action(0, 5);
    JuiSaveChunk chunk = jui_engine_save_take(&engine);
    uint32_t want_len = (uint32_t)strlen(want);
    CHECK_EQ_U64(test, chunk.flags, jui_save_begun | jui_save_ended);
    CHECK_EQ_U64(test, chunk.name.length, want_len);
    CHECK_EQ_U64(test, memcmp(chunk.name.bytes, want, want_len), 0);
    CHECK_EQ_U64(test, chunk.bytes.length, exp);
    CHECK_EQ_U64(test, memcmp(chunk.bytes.bytes, expected, exp), 0);
}

static void fill_ascii(char *out, uint32_t count, const char *tail) {
    memset(out, 'a', count);
    uint32_t tail_len = (uint32_t)strlen(tail);
    memcpy(out + count, tail, tail_len);
    out[count + tail_len] = 0;
}

static void export_name_lengths_and_ascii_edges(ctest_t *test) {
    uint32_t exp = setup_single_row_export();
    char want[140];
    fill_ascii(want, 123, ".csv");
    fill_ascii(cell_text, 123, "");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(want, 124, ".csv");
    fill_ascii(cell_text, 124, "");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 125, "");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 128, "");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 200, "");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 196, ".csv");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 121, ".csv");
    check_export_name(test, cell_text, cell_text, exp);
    fill_ascii(cell_text, 124, ".CSV");
    check_export_name(test, cell_text, cell_text, exp);
    fill_ascii(cell_text, 120, ".csvX.csv");
    fill_ascii(want, 120, ".csv");
    check_export_name(test, cell_text, want, exp);
}

static void check_multibyte_edge(ctest_t *test, uint32_t total, uint32_t start, const char *glyph) {
    char want[140];
    uint32_t glyph_len = (uint32_t)strlen(glyph);
    memset(cell_text, 'a', total);
    memcpy(cell_text + start, glyph, glyph_len);
    cell_text[total] = 0;
    fill_ascii(want, start, ".csv");
    uint32_t exp = append_csv_line(expected, 0, "text", 4);
    exp = append_csv_line(expected, exp, "alpha", 5);
    check_export_name(test, cell_text, want, exp);
}

static void export_name_multibyte_edges(ctest_t *test) {
    (void)setup_single_row_export();
    check_multibyte_edge(test, 125, 123, "\xd0\xb0");
    check_multibyte_edge(test, 128, 123, "\xd0\xb0");
    check_multibyte_edge(test, 200, 123, "\xd0\xb0");
    check_multibyte_edge(test, 128, 122, "\xe2\x82\xac");
    check_multibyte_edge(test, 128, 123, "\xe2\x82\xac");
    check_multibyte_edge(test, 128, 121, "\xf0\x9f\x98\x80");
    check_multibyte_edge(test, 128, 122, "\xf0\x9f\x98\x80");
    check_multibyte_edge(test, 128, 123, "\xf0\x9f\x98\x80");
    check_multibyte_edge(test, 128, 124, "\xf0\x9f\x98\x80");
}

static void export_name_short_and_special_cases(ctest_t *test) {
    uint32_t exp = setup_single_row_export();
    char want[140];
    fill_ascii(cell_text, 121, "\xd0\xb0");
    fill_ascii(want, 121, "\xd0\xb0.csv");
    check_export_name(test, cell_text, want, exp);
    fill_ascii(cell_text, 122, "\xd0\xb0");
    fill_ascii(want, 122, "\xd0\xb0.csv");
    check_export_name(test, cell_text, want, exp);
    check_export_name(test, "orders", "orders.csv", exp);
    check_export_name(test, "", "root.csv", exp);
    check_export_name(test, 0, "root.csv", exp);
    check_export_name(test, ".csv", "root.csv", exp);
    check_export_name(test, ".CSV", "root.csv", exp);
    check_export_name(test, ".CsV", "root.csv", exp);
    check_export_name(test, "ab.csv", "ab.csv", exp);
    check_export_name(test, "ab.CSV", "ab.CSV", exp);
}

static void export_second_press_while_running_does_nothing(ctest_t *test) {
    uint32_t expected_length = setup_resumable_export();
    CHECK_EQ_U64(test, add_export_named("first", 5, 13), jui_apply_ok);
    CHECK_EQ_U64(test, add_export_named("second", 6, 14), jui_apply_ok);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)sdk_action(0, 5);
    CHECK(test, engine.calls.save.open);
    JuiSaveChunk first = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, first.flags, jui_save_begun);
    CHECK_EQ_U64(test, first.name.length, 9);
    CHECK_EQ_U64(test, memcmp(first.name.bytes, "first.csv", 9), 0);
    memcpy(exported, first.bytes.bytes, first.bytes.length);
    uint32_t used = first.bytes.length;
    uint32_t flags = 0;
    (void)sdk_action(0, 6);
    CHECK_EQ_U64(test, engine.calls.save.length, 0);
    CHECK_EQ_U64(test, engine.calls.save.flags, 0);
    table_package()->components[0].paint(0, sdk_point(0, 0), sdk_size(400, 300));
    used = collect_save_chunk(used, &flags);
    CHECK_EQ_U64(test, flags, jui_save_ended);
    CHECK_EQ_U64(test, used, expected_length);
    CHECK_EQ_U64(test, memcmp(exported, expected, expected_length), 0);
}

CTEST_SUITE("table_export",
            { "grid_filter_evals_do_not_grow_with_length", grid_filter_evals_do_not_grow_with_length },
            { "export_matches_exact_bytes_across_boundaries", export_matches_exact_bytes_across_boundaries },
            { "export_resumes_after_save_fills_without_byte_loop", export_resumes_after_save_fills_without_byte_loop },
            { "export_name_lengths_and_ascii_edges", export_name_lengths_and_ascii_edges },
            { "export_name_multibyte_edges", export_name_multibyte_edges },
            { "export_name_short_and_special_cases", export_name_short_and_special_cases },
            { "export_second_press_while_running_does_nothing", export_second_press_while_running_does_nothing })
