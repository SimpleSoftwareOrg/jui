#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "records/records.h"

enum {
    buf_bytes = 32768, prog_bytes = 256, basic_cat = 0, work_cat = 1, slot_root = 0, slot_btn = 1, slot_btn_text = 2, slot_palette = 3,
    view_wide = 800, view_high = 600, ms_us = 1000, settle_ms = 250, short_ms = 50,
    key_enter = records_key_named_base + records_named_enter, key_escape = records_key_named_base + records_named_escape,
    key_down = records_key_named_base + records_named_arrow_down, key_page_down = records_key_named_base + records_named_page_down,
    key_tab = records_key_named_base + records_named_tab
};
typedef struct { const char *key, *label, *note, *group, *keys, *sign; } RowSpec;

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char work_id[] = "io.github.simplesoftwareorg.jui.work.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t rec_buf[buf_bytes];
static uint8_t prog_buf[prog_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t seq, failures;
static uint64_t now_us;

static void *rec_begin(uint32_t kind) {
    seq++;
    records_writer_open(&writer, rec_buf, buf_bytes, seq);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan rec_str(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void rec_end(void) {
    failures += jui_engine_apply(&engine, (JuiBytes){rec_buf, records_writer_finish(&writer)}) != jui_apply_ok ? 1 : 0;
}

static void put_catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *rec = rec_begin(records_kind_catalog);
    rec->catalog = slot;
    rec->catalog_hash = hash;
    rec->catalog_id = rec_str(name);
    rec_end();
}

static void put_basic_comp(uint32_t slot, const char *ident, const char *kind) {
    RecordsComponent *rec = rec_begin(records_kind_component);
    rec->component = slot;
    rec->type = RECORDS_NONE;
    rec->component_id = rec_str(ident);
    rec->type_name = rec_str(kind);
    rec_end();
}

static void put_children(uint32_t parent, const uint32_t *kids, uint32_t count) {
    RecordsChildren *rec = rec_begin(records_kind_children);
    rec->component = parent;
    rec->key = RECORDS_NONE;
    rec->template = RECORDS_NONE;
    rec->count = count;
    rec->key_name = rec_str("children");
    rec->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    rec_end();
}

static void put_prop_text(uint32_t comp, uint32_t slot, const char *text) {
    RecordsProperty *rec = rec_begin(records_kind_property);
    rec->component = comp;
    rec->key = slot;
    rec->value = records_value_string;
    rec->text = rec_str(text);
    rec_end();
}

static void put_prop_prog(uint32_t comp, uint32_t slot) {
    uint32_t len = records_program_finish(&prog, prog_buf, prog_bytes);
    RecordsProperty *rec = rec_begin(records_kind_property);
    rec->component = comp;
    rec->key = slot;
    rec->value = records_value_program;
    rec->text = records_writer_tail(&writer, prog_buf, len);
    rec_end();
}

static void put_bound(uint32_t slot, const char *path) {
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    put_prop_prog(slot_palette, slot);
}

static void put_action(uint32_t slot, const char *name, const char *ctx_key, const char *ctx_path) {
    static const uint8_t key_name[] = "name", key_ctx[] = "context";
    records_program_reset(&prog);
    records_program_text(&prog, records_op_string, key_name, 4);
    records_program_text(&prog, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_text(&prog, records_op_string, key_ctx, 7);
    records_program_text(&prog, records_op_string, (const uint8_t *)ctx_key, (uint32_t)strlen(ctx_key));
    records_program_text(&prog, records_op_path, (const uint8_t *)ctx_path, (uint32_t)strlen(ctx_path));
    records_program_emit(&prog, records_op_object, 1, 0);
    records_program_emit(&prog, records_op_object, 2, 0);
    put_prop_prog(slot_palette, slot);
}

static void data_put(const char *path, uint32_t kind, uint32_t flag, const char *text) {
    RecordsDataWrite *rec = rec_begin(records_kind_data_write);
    rec->value = kind;
    rec->number = flag;
    rec->path = rec_str(path);
    if (text != 0) {
        rec->text = rec_str(text);
    }
    rec_end();
}

static void data_kind(const char *path, uint32_t value) { data_put(path, value, 0, 0); }
static void data_bool(const char *path, bool flag) { data_put(path, records_value_boolean, flag ? 1 : 0, 0); }
static void data_text(const char *path, const char *text) { data_put(path, records_value_string, 0, text); }

static void put_row_field(uint32_t row, const char *field, const char *value) {
    char path[64];
    if (value != 0 && snprintf(path, sizeof path, "/rows/%u/%s", row, field) > 0) {
        data_text(path, value);
    }
}

static void data_rows(const RowSpec *rows, uint32_t count) {
    static const char *const names[] = {"key", "label", "note", "group", "keys", "sign"};
    char path[64];
    data_kind("/rows", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        (void)snprintf(path, sizeof path, "/rows/%u", i);
        data_kind(path, records_value_object);
        const char *const vals[] = {rows[i].key, rows[i].label, rows[i].note, rows[i].group, rows[i].keys, rows[i].sign};
        for (uint32_t j = 0; j < 6; j++) {
            put_row_field(i, names[j], vals[j]);
        }
    }
}

static void data_numbered_rows(uint32_t count) {
    char key[24];
    char label[32];
    char path[64];
    data_kind("/rows", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        (void)snprintf(path, sizeof path, "/rows/%u", i);
        data_kind(path, records_value_object);
        (void)snprintf(key, sizeof key, "row-%u", i);
        (void)snprintf(label, sizeof label, "Item %u", i);
        put_row_field(i, "key", key);
        put_row_field(i, "label", label);
    }
}

static void frame_at(uint32_t add_ms) {
    now_us += (uint64_t)add_ms * ms_us;
    RecordsFrame *rec = rec_begin(records_kind_frame);
    rec->time = now_us;
    rec->wall = now_us / ms_us;
    rec_end();
    jui_engine_frame(&engine);
}

static void send_key(uint32_t code, uint32_t mods) {
    RecordsKey *rec = rec_begin(records_kind_key);
    rec->time = now_us;
    rec->phase = records_key_down;
    rec->code = code;
    rec->modifiers = mods;
    rec_end();
}

static void send_text(uint32_t phase, const char *text) {
    RecordsText *rec = rec_begin(records_kind_text);
    rec->time = now_us;
    rec->phase = phase;
    rec->text = rec_str(text);
    rec_end();
}

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsPointer *rec = rec_begin(records_kind_pointer);
    rec->time = now_us;
    rec->phase = phase;
    rec->pos_x = (int32_t)left * jui_pointer_unit;
    rec->pos_y = (int32_t)top * jui_pointer_unit;
    rec_end();
}

static void put_work_palette(void) {
    static const char *const paths[] = {"/open", "/query", "/rows", "/chosen"}, *const words[] = {"Find anything", "Search", "Nothing found"};
    static const uint32_t bslots[] = {work_palette_open, work_palette_query, work_palette_rows, work_palette_chosen};
    static const uint32_t wslots[] = {work_palette_label, work_palette_placeholder, work_palette_empty_text};
    RecordsComponent *pal = rec_begin(records_kind_component);
    pal->component = slot_palette;
    pal->catalog = work_cat;
    pal->type = work_palette;
    pal->component_id = rec_str("palette");
    rec_end();
    for (uint32_t i = 0; i < 4; i++) {
        put_bound(bslots[i], paths[i]);
    }
    for (uint32_t i = 0; i < 3; i++) {
        put_prop_text(slot_palette, wslots[i], words[i]);
    }
    put_action(work_palette_action, "take", "key", "/chosen");
    put_action(work_palette_query_action, "search", "query", "/query");
}

static void put_basic_text(void) {
    RecordsProperty *rec = rec_begin(records_kind_property);
    rec->component = slot_btn_text;
    rec->key = RECORDS_NONE;
    rec->key_name = rec_str("text");
    rec->value = records_value_string;
    rec->text = rec_str("Open");
    rec_end();
}

static void setup_scene(bool opened, const char *query) {
    static const uint32_t root_kids[] = {slot_btn, slot_palette}, btn_kids[] = {slot_btn_text};
    jui_engine_init(&engine);
    seq = 0;
    failures = 0;
    now_us = 1000000;
    put_catalog(basic_cat, basic_id, 0);
    put_catalog(work_cat, work_id, work_package()->catalog_hash);
    failures += jui_engine_register(&engine, work_package()) != jui_package_ok ? 1 : 0;
    RecordsSurfaceCreate *surf = rec_begin(records_kind_surface_create);
    surf->catalog = basic_cat;
    surf->surface_id = rec_str("main");
    rec_end();
    RecordsViewport *view = rec_begin(records_kind_viewport);
    view->width = view_wide;
    view->height = view_high;
    view->scale = jui_scale_unit;
    rec_end();
    put_basic_comp(slot_root, "root", "Column");
    put_basic_comp(slot_btn, "opener", "Button");
    put_basic_comp(slot_btn_text, "opener_text", "Text");
    put_basic_text();
    put_children(slot_btn, btn_kids, 1);
    put_work_palette();
    put_children(slot_root, root_kids, 2);
    data_bool("/open", opened);
    data_text("/query", query);
    data_text("/chosen", "");
    data_kind("/rows", records_value_array);
}

static uint32_t data_node(const char *path) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
}

static bool data_flag(const char *path) {
    uint32_t node = data_node(path);
    return node != jui_data_none && jui_data_flag(&engine.data, node);
}

static bool data_is_text(const char *path, const char *wanted) {
    uint32_t node = data_node(path);
    JuiBytes got = node != jui_data_none ? jui_data_text(&engine.data, node) : (JuiBytes){0, 0};
    return node != jui_data_none && got.length == strlen(wanted) && memcmp(got.bytes, wanted, got.length) == 0;
}

static bool draws_text(const char *wanted) {
    uint32_t len = (uint32_t)strlen(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        JuiBytes got = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (engine.frame.draws[i].kind == jui_draw_text && got.length == len && memcmp(got.bytes, wanted, len) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_bytes(const uint8_t *hay, uint32_t hlen, const char *needle) {
    uint32_t nlen = (uint32_t)strlen(needle);
    for (uint32_t i = 0; hlen >= nlen && i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t action_count(const char *last_has) {
    JuiBytes out = jui_engine_outbox(&engine);
    uint32_t count = 0, last = 0, last_len = 0;
    for (uint32_t off = 0; off < out.length;) {
        RecordsHeader hdr;
        memcpy(&hdr, out.bytes + off, sizeof hdr);
        count += hdr.kind == records_kind_action ? 1 : 0;
        last = hdr.kind == records_kind_action ? off : last;
        last_len = hdr.kind == records_kind_action ? hdr.length : last_len;
        off += hdr.length;
    }
    return last_has != 0 && !has_bytes(out.bytes + last, last_len, last_has) ? UINT32_MAX : count;
}

static void rows_before_first_letter(ctest_t *test) {
    static const RowSpec rows[] = {{"costs", "Costs", "Monthly", "Pages", "Ctrl+K", "item"}};
    setup_scene(true, "");
    data_rows(rows, 1);
    frame_at(0);
    CHECK_EQ_U64(test, failures, 0);
    CHECK(test, draws_text("Costs"));
    CHECK(test, draws_text("Pages"));
    CHECK(test, draws_text("Ctrl+K"));
}

static void enter_takes_what_the_person_saw(ctest_t *test) {
    static const RowSpec first[] = {{"safe", "Safe item", 0, 0, 0, 0}};
    static const RowSpec swapped[] = {{"danger", "Other item", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(first, 1);
    frame_at(0);
    frame_at(settle_ms);
    data_rows(swapped, 1);
    frame_at(0);
    frame_at(short_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 0);
    CHECK(test, data_flag("/open"));
    CHECK(test, data_is_text("/chosen", ""));
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count("danger"), 1);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is_text("/chosen", "danger"));
}

static void sixty_rows_page_down_reaches_end(ctest_t *test) {
    setup_scene(true, "");
    data_numbered_rows(60);
    frame_at(0);
    frame_at(settle_ms);
    for (uint32_t i = 0; i < 20; i++) {
        send_key(key_page_down, 0);
        frame_at(0);
    }
    CHECK(test, draws_text("Item 59"));
    jui_engine_outbox_clear(&engine);
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count("row-59"), 1);
    CHECK(test, data_is_text("/chosen", "row-59"));
}

static void ten_letters_in_a_second_send_at_most_nine_queries(ctest_t *test) {
    static const char *const letters = "abcdefghij";
    char word[4] = {0};
    setup_scene(true, "");
    frame_at(0);
    jui_engine_outbox_clear(&engine);
    for (uint32_t i = 0; i < 10; i++) {
        word[0] = letters[i];
        send_text(records_text_commit, word);
        frame_at(i < 9 ? 100 : 120);
    }
    frame_at(150);
    uint32_t sent = action_count("abcdefghij");
    CHECK(test, sent >= 1 && sent <= 9);
    CHECK(test, data_is_text("/query", "abcdefghij"));
}

static void open_from_button(const RowSpec *rows, uint32_t count) {
    setup_scene(false, "");
    data_rows(rows, count);
    frame_at(0);
    send_key(key_tab, 0);
    frame_at(0);
    data_bool("/open", true);
    frame_at(0);
    frame_at(settle_ms);
}

static void tap_ground(void) {
    send_pointer(records_pointer_down, 4, 4);
    send_pointer(records_pointer_up, 4, 4);
    frame_at(0);
}

static void focus_returns_on_close(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    open_from_button(rows, 1);
    uint32_t btn = jui_component_row(&engine.tables, slot_btn);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_palette));
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    send_key(key_escape, 0);
    frame_at(0);
    CHECK(test, !data_flag("/open"));
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    tap_ground();
    CHECK(test, !data_flag("/open"));
    CHECK_EQ_U64(test, engine.focus.row, btn);
    open_from_button(rows, 1);
    data_bool("/open", false);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.row, btn);
}

static void choice_stays_on_key_when_rows_inserted_before(ctest_t *test) {
    static const RowSpec initial[] = {{"first", "First", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    static const RowSpec shifted[] = {{"zero", "Zero", 0, 0, 0, 0}, {"first", "First", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    static const RowSpec removed[] = {{"zero", "Zero", 0, 0, 0, 0}, {"second", "Second", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(initial, 2);
    frame_at(0);
    send_key(key_down, 0);
    frame_at(0);
    data_rows(shifted, 3);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "second"));
    data_bool("/open", true);
    frame_at(0);
    send_key(key_down, 0);
    frame_at(0);
    data_rows(removed, 2);
    frame_at(0);
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "zero"));
}

static void composing_enter_belongs_to_ime(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    setup_scene(true, "");
    data_rows(rows, 1);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
    send_text(records_text_preedit, "ka");
    frame_at(0);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 0);
    CHECK(test, data_flag("/open"));
    send_text(records_text_commit, "ka");
    frame_at(0);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, !data_flag("/open"));
}

static void closed_draws_nothing(ctest_t *test) {
    static const RowSpec rows[] = {{"one", "One", 0, 0, 0, 0}};
    setup_scene(false, "");
    data_rows(rows, 1);
    frame_at(0);
    uint32_t pal_row = jui_component_row(&engine.tables, slot_palette), draws = 0, targets = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        uint32_t node = engine.frame.draws[i].node;
        draws += node < engine.frame.nodes && engine.frame.row[node] == pal_row ? 1 : 0;
    }
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        targets += engine.frame.targets[i].row == pal_row ? 1 : 0;
    }
    CHECK_EQ_U64(test, failures | draws | targets | engine.frame.a11y_rows.count, 0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

CTEST_SUITE("palette", {"rows_before_first_letter", rows_before_first_letter},
            {"enter_takes_what_the_person_saw", enter_takes_what_the_person_saw},
            {"sixty_rows_page_down_reaches_end", sixty_rows_page_down_reaches_end},
            {"ten_letters_in_a_second_send_at_most_nine_queries", ten_letters_in_a_second_send_at_most_nine_queries},
            {"focus_returns_on_close", focus_returns_on_close},
            {"choice_stays_on_key_when_rows_inserted_before", choice_stays_on_key_when_rows_inserted_before},
            {"composing_enter_belongs_to_ime", composing_enter_belongs_to_ime},
            {"closed_draws_nothing", closed_draws_nothing})
