#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "records/records.h"

enum {
    buf_bytes = 65536,
    prog_bytes = 256,
    basic_cat = 0,
    work_cat = 1,
    slot_root = 0,
    slot_palette = 1,
    view_wide = 800,
    view_high = 600,
    ms_us = 1000,
    settle_ms = 250,
    key_enter = records_key_named_base + records_named_enter,
    key_down = records_key_named_base + records_named_arrow_down,
    key_up = records_key_named_base + records_named_arrow_up,
    key_home = records_key_named_base + records_named_home,
    key_end = records_key_named_base + records_named_end,
    key_left = records_key_named_base + records_named_arrow_left,
    key_right = records_key_named_base + records_named_arrow_right,
    key_page_down = records_key_named_base + records_named_page_down
};

typedef struct {
    const char *key;
    const char *label;
    const char *note;
    const char *group;
    const char *keys;
} RowSpec;

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char work_id[] = "io.github.simplesoftwareorg.jui.work.v1";

static JuiEngine engine;
static _Alignas(8) uint8_t rec_buf[buf_bytes];
static uint8_t prog_buf[prog_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t seq;
static uint32_t failures;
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
    uint32_t len = records_writer_finish(&writer);
    JuiBytes bytes = {rec_buf, len};
    failures += jui_engine_apply(&engine, bytes) != jui_apply_ok ? 1 : 0;
}

static void put_catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *rec = rec_begin(records_kind_catalog);
    rec->catalog = slot;
    rec->catalog_hash = hash;
    rec->catalog_id = rec_str(name);
    rec_end();
}

static void put_viewport(uint32_t width, uint32_t height) {
    RecordsViewport *rec = rec_begin(records_kind_viewport);
    rec->width = width;
    rec->height = height;
    rec->scale = jui_scale_unit;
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

static void put_bound(uint32_t comp, uint32_t slot, const char *path) {
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    put_prop_prog(comp, slot);
}

static void put_action(uint32_t comp, uint32_t slot, const char *name) {
    records_program_reset(&prog);
    records_program_text(&prog, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&prog, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_emit(&prog, records_op_object, 1, 0);
    put_prop_prog(comp, slot);
}

static void data_kind(const char *path, uint32_t value) {
    RecordsDataWrite *rec = rec_begin(records_kind_data_write);
    rec->value = value;
    rec->path = rec_str(path);
    rec_end();
}

static void data_bool(const char *path, bool flag) {
    RecordsDataWrite *rec = rec_begin(records_kind_data_write);
    rec->value = records_value_boolean;
    rec->number = flag ? 1 : 0;
    rec->path = rec_str(path);
    rec_end();
}

static void data_text(const char *path, const char *text) {
    RecordsDataWrite *rec = rec_begin(records_kind_data_write);
    rec->value = records_value_string;
    rec->path = rec_str(path);
    rec->text = rec_str(text);
    rec_end();
}

static void put_row_field(uint32_t row, const char *field, const char *value) {
    char path[64];
    int len = snprintf(path, sizeof path, "/rows/%u/%s", row, field);
    if (len > 0 && len < (int)sizeof path && value != 0) {
        data_text(path, value);
    }
}

static void data_rows(const RowSpec *rows, uint32_t count) {
    char path[64];
    data_kind("/rows", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        (void)snprintf(path, sizeof path, "/rows/%u", i);
        data_kind(path, records_value_object);
        put_row_field(i, "key", rows[i].key);
        put_row_field(i, "label", rows[i].label);
        put_row_field(i, "note", rows[i].note);
        put_row_field(i, "group", rows[i].group);
        put_row_field(i, "keys", rows[i].keys);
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

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsPointer *rec = rec_begin(records_kind_pointer);
    rec->time = now_us;
    rec->phase = phase;
    rec->pos_x = (int32_t)left * jui_pointer_unit;
    rec->pos_y = (int32_t)top * jui_pointer_unit;
    rec_end();
}

static void setup_scene(bool bind_chosen, uint32_t width, const char *query) {
    static const uint32_t kids[] = {slot_palette};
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
    put_viewport(width, view_high);
    RecordsComponent *root = rec_begin(records_kind_component);
    root->component = slot_root;
    root->type = RECORDS_NONE;
    root->component_id = rec_str("root");
    root->type_name = rec_str("Column");
    rec_end();
    RecordsComponent *pal = rec_begin(records_kind_component);
    pal->component = slot_palette;
    pal->catalog = work_cat;
    pal->type = work_palette;
    pal->component_id = rec_str("palette");
    rec_end();
    RecordsChildren *kids_rec = rec_begin(records_kind_children);
    kids_rec->component = slot_root;
    kids_rec->key = RECORDS_NONE;
    kids_rec->template = RECORDS_NONE;
    kids_rec->count = 1;
    kids_rec->key_name = rec_str("children");
    kids_rec->list = records_writer_tail(&writer, kids, (uint32_t)sizeof kids);
    rec_end();
    put_bound(slot_palette, work_palette_open, "/open");
    put_bound(slot_palette, work_palette_query, "/query");
    put_bound(slot_palette, work_palette_rows, "/rows");
    if (bind_chosen) {
        put_bound(slot_palette, work_palette_chosen, "/chosen");
    }
    put_prop_text(slot_palette, work_palette_label, "Find anything");
    put_prop_text(slot_palette, work_palette_placeholder, "Search");
    put_prop_text(slot_palette, work_palette_empty_text, "Nothing found");
    put_action(slot_palette, work_palette_action, "take");
    put_action(slot_palette, work_palette_query_action, "search");
    data_bool("/open", true);
    data_text("/query", query);
    data_text("/chosen", "");
    data_kind("/rows", records_value_array);
}

static uint32_t action_count(void) {
    JuiBytes out = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t off = 0; off < out.length;) {
        RecordsHeader hdr;
        memcpy(&hdr, out.bytes + off, sizeof hdr);
        count += hdr.kind == records_kind_action ? 1 : 0;
        off += hdr.length;
    }
    return count;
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

static const JuiDraw *find_draw_text(const char *wanted) {
    uint32_t len = (uint32_t)strlen(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        JuiBytes got = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (engine.frame.draws[i].kind == jui_draw_text && got.length == len && memcmp(got.bytes, wanted, len) == 0) {
            return &engine.frame.draws[i];
        }
    }
    return 0;
}

static uint32_t count_role(uint32_t role) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        count += engine.frame.a11y_rows.rows[i].role == role ? 1 : 0;
    }
    return count;
}

static const JuiA11yRow *find_role(uint32_t role, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        if (engine.frame.a11y_rows.rows[i].role == role) {
            if (seen == index) {
                return &engine.frame.a11y_rows.rows[i];
            }
            seen++;
        }
    }
    return 0;
}

static JuiBytes row_name(const JuiA11yRow *row) {
    return jui_frame_text(&engine.frame, row->text_offset, row->text_length);
}

static bool bytes_are(JuiBytes got, const char *wanted) {
    uint32_t len = (uint32_t)strlen(wanted);
    return got.length == len && memcmp(got.bytes, wanted, len) == 0;
}

static bool data_is_text(const char *path, const char *wanted) {
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    if (node == jui_data_none) {
        return false;
    }
    return bytes_are(jui_data_text(&engine.data, node), wanted);
}

static void heading_is_no_target(ctest_t *test) {
    static const RowSpec rows[] = {{"a", "Alpha", 0, "Pages", 0}, {"b", "Beta", 0, "Actions", 0}};
    setup_scene(true, view_wide, "");
    data_rows(rows, 2);
    frame_at(0);
    frame_at(settle_ms);
    const JuiDraw *heading = find_draw_text("Pages");
    CHECK(test, heading != 0);
    if (heading == 0) {
        return;
    }
    uint32_t mid_x = sdk_left(heading->point) + 10;
    uint32_t mid_y = sdk_top(heading->point) + 4;
    jui_engine_outbox_clear(&engine);
    send_pointer(records_pointer_move, mid_x, mid_y);
    frame_at(0);
    CHECK_EQ_U64(test, engine.frame.marks.pointed_cursor, jui_pointed_nothing);
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_text);
    send_pointer(records_pointer_down, mid_x, mid_y);
    send_pointer(records_pointer_up, mid_x, mid_y);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(), 0);
    send_key(key_up, 0);
    frame_at(0);
    const JuiA11yRow *opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && (opt->flags & sdk_a11y_active) != 0);
}

static void hundred_rows_and_hundred_and_one(ctest_t *test) {
    setup_scene(true, view_wide, "");
    data_numbered_rows(100);
    frame_at(0);
    const JuiA11yRow *opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && opt->down[1] == 100);
    CHECK(test, count_role(sdk_role_option) <= 48);
    data_numbered_rows(101);
    frame_at(0);
    opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && opt->down[1] == 100);
    frame_at(settle_ms);
    for (uint32_t i = 0; i < 40; i++) {
        send_key(key_page_down, 0);
        frame_at(0);
    }
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "row-99"));
}

static void row_without_key_or_label_is_left_out_and_told(ctest_t *test) {
    static const RowSpec rows[] = {{0, "No key", 0, 0, 0}, {"no-lbl", 0, 0, 0, 0}, {"ok", "Valid", 0, 0, 0}};
    setup_scene(true, view_wide, "");
    data_rows(rows, 3);
    frame_at(0);
    CHECK(test, !draws_text("No key"));
    CHECK(test, draws_text("Valid"));
    CHECK_EQ_U64(test, count_role(sdk_role_option), 1);
    uint32_t row = jui_component_row(&engine.tables, slot_palette);
    CHECK(test, jui_component_noted(&engine.tables, row, jui_note_unshown_told));
}

static void chosen_unbound_still_sends_action(ctest_t *test) {
    static const RowSpec rows[] = {{"only", "Only row", 0, 0, 0}};
    setup_scene(false, view_wide, "");
    data_rows(rows, 1);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(), 1);
    CHECK(test, data_is_text("/chosen", ""));
}

static void empty_states_and_initial_selection(ctest_t *test) {
    setup_scene(true, view_wide, "");
    frame_at(0);
    CHECK(test, !draws_text("Nothing found"));
    CHECK_EQ_U64(test, count_role(sdk_role_listbox), 0);
    data_text("/query", "zzz");
    frame_at(0);
    CHECK(test, draws_text("Nothing found"));
    setup_scene(true, view_wide, "alpha");
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.anchor, 0);
    CHECK_EQ_U64(test, engine.focus.caret, 5);
}

static uint32_t role_of_slot(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        uint32_t node = engine.frame.a11y[i].node;
        if (node < engine.frame.nodes && engine.frame.row[node] == row) {
            return engine.frame.a11y[i].role;
        }
    }
    return sdk_role_none;
}

static void a11y_and_pointer_hover(ctest_t *test) {
    static const RowSpec rows[] = {{"a", "Alpha", "Note", "Pages", "Ctrl+A"}, {"b", "Beta", 0, "Pages", "Ctrl+B"}};
    setup_scene(true, view_wide, "");
    data_rows(rows, 2);
    frame_at(0);
    CHECK_EQ_U64(test, role_of_slot(slot_palette), sdk_role_combobox);
    CHECK_EQ_U64(test, count_role(sdk_role_listbox), 1);
    const JuiA11yRow *list = find_role(sdk_role_listbox, 0);
    CHECK(test, list != 0 && list->column == 0);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    const JuiA11yRow *second = find_role(sdk_role_option, 1);
    CHECK(test, first != 0 && bytes_are(row_name(first), "Pages, Alpha, Note, Ctrl+A"));
    CHECK(test, first->down[0] == 1 && first->down[1] == 2);
    CHECK(test, (first->flags & (sdk_a11y_active | sdk_a11y_selected)) == (sdk_a11y_active | sdk_a11y_selected));
    CHECK(test, second != 0 && bytes_are(row_name(second), "Beta, Ctrl+B"));
    const JuiA11yRow *status = find_role(sdk_role_status, 0);
    CHECK(test, status != 0 && (status->flags & sdk_a11y_live_polite) != 0);
    if (second == 0) {
        return;
    }
    send_pointer(records_pointer_move, sdk_left(second->point) + 10, sdk_top(second->point) + 10);
    frame_at(settle_ms);
    CHECK_EQ_U64(test, engine.frame.marks.pointed_cursor, jui_pointed_press);
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_text);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "a"));
    setup_scene(true, 390, "");
    data_rows(rows, 2);
    frame_at(0);
    CHECK(test, !draws_text("Ctrl+A"));
}

static void text_keys_belong_to_field(ctest_t *test) {
    static const RowSpec rows[] = {{"a", "Alpha", 0, 0, 0}, {"b", "Beta", 0, 0, 0}};
    setup_scene(true, view_wide, "hello world");
    data_rows(rows, 2);
    frame_at(0);
    send_key(key_right, 0);
    send_key(key_left, records_modifier_control);
    send_key(key_home, 0);
    send_key(key_end, 0);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.caret, 11);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    CHECK(test, first != 0 && (first->flags & sdk_a11y_active) != 0);
    CHECK_EQ_U64(test, failures, 0);
}

CTEST_SUITE("palette_rows",
            {"heading_is_no_target", heading_is_no_target},
            {"hundred_rows_and_hundred_and_one", hundred_rows_and_hundred_and_one},
            {"row_without_key_or_label_is_left_out_and_told", row_without_key_or_label_is_left_out_and_told},
            {"chosen_unbound_still_sends_action", chosen_unbound_still_sends_action},
            {"empty_states_and_initial_selection", empty_states_and_initial_selection},
            {"a11y_and_pointer_hover", a11y_and_pointer_hover},
            {"text_keys_belong_to_field", text_keys_belong_to_field})
