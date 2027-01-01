#include "kit.h"
#include "rt/conv.h"

#include <stdio.h>
#include <string.h>

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char work_id[] = "io.github.simplesoftwareorg.jui.work.v1";
JuiEngine engine;
static _Alignas(8) uint8_t rec_buf[buf_bytes];
static uint8_t prog_buf[prog_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
uint32_t failures;
static uint32_t seq;
static uint64_t now_us;

enum { number_bytes = sizeof(uint32_t) };

static uint32_t length_of(const char *text) {
    return conv_at_most_u32(strlen(text));
}

static void *rec_begin(uint32_t kind) {
    seq++;
    records_writer_open(&writer, rec_buf, buf_bytes, seq);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan rec_str(const char *text) {
    return records_writer_tail(&writer, text, length_of(text));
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
    rec->list = records_writer_tail(&writer, kids, count * number_bytes);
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

void put_bound(uint32_t slot, const char *path) {
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, length_of(path));
    put_prop_prog(slot_palette, slot);
}

static void put_action(uint32_t slot, const char *name, const char *ctx_key, const char *ctx_path) {
    static const uint8_t key_name[] = "name", key_ctx[] = "context";
    records_program_reset(&prog);
    records_program_text(&prog, records_op_string, key_name, 4);
    records_program_text(&prog, records_op_string, (const uint8_t *)name, length_of(name));
    records_program_text(&prog, records_op_string, key_ctx, 7);
    records_program_text(&prog, records_op_string, (const uint8_t *)ctx_key, length_of(ctx_key));
    records_program_text(&prog, records_op_path, (const uint8_t *)ctx_path, length_of(ctx_path));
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

void data_kind(const char *path, uint32_t value) { data_put(path, value, 0, 0); }
void data_bool(const char *path, bool flag) { data_put(path, records_value_boolean, flag ? 1 : 0, 0); }
void data_text(const char *path, const char *text) { data_put(path, records_value_string, 0, text); }

static void put_row_field(uint32_t row, const char *field, const char *value) {
    char path[64];
    if (value != 0 && snprintf(path, sizeof path, "/rows/%u/%s", row, field) > 0) {
        data_text(path, value);
    }
}

void data_rows(const RowSpec *rows, uint32_t count) {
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

void data_numbered_rows(uint32_t count) {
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

void frame_at(uint32_t add_ms) {
    now_us += (uint64_t)add_ms * ms_us;
    RecordsFrame *rec = rec_begin(records_kind_frame);
    rec->time = now_us;
    rec->wall = now_us / ms_us;
    rec_end();
    jui_engine_frame(&engine);
}

void send_key(uint32_t code, uint32_t mods) {
    RecordsKey *rec = rec_begin(records_kind_key);
    rec->time = now_us;
    rec->phase = records_key_down;
    rec->code = code;
    rec->modifiers = mods;
    rec_end();
}

void send_text(uint32_t phase, const char *text) {
    RecordsText *rec = rec_begin(records_kind_text);
    rec->time = now_us;
    rec->phase = phase;
    rec->text = rec_str(text);
    rec_end();
}

void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsPointer *rec = rec_begin(records_kind_pointer);
    rec->time = now_us;
    rec->phase = phase;
    rec->pos_x = (int32_t)left * jui_pointer_unit;
    rec->pos_y = (int32_t)top * jui_pointer_unit;
    rec_end();
}

static void put_work_palette(uint32_t bindings) {
    static const char *const paths[] = {"/open", "/query", "/rows", "/chosen"}, *const words[] = {"Find anything", "Search", "Nothing found"};
    static const uint32_t bslots[] = {work_palette_open, work_palette_query, work_palette_rows, work_palette_chosen};
    static const uint32_t wslots[] = {work_palette_label, work_palette_placeholder, work_palette_empty_text};
    RecordsComponent *pal = rec_begin(records_kind_component);
    pal->component = slot_palette;
    pal->catalog = work_cat;
    pal->type = work_palette;
    pal->component_id = rec_str("palette");
    rec_end();
    for (uint32_t i = 0; i < bindings; i++) {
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

static void open_surface(uint32_t width) {
    RecordsSurfaceCreate *surf = rec_begin(records_kind_surface_create);
    surf->catalog = basic_cat;
    surf->surface_id = rec_str("main");
    rec_end();
    RecordsViewport *view = rec_begin(records_kind_viewport);
    view->width = width;
    view->height = view_high;
    view->scale = jui_scale_unit;
    rec_end();
}

static void put_parts(uint32_t bindings) {
    static const uint32_t root_kids[] = {slot_btn, slot_palette}, btn_kids[] = {slot_btn_text};
    put_basic_comp(slot_root, "root", "Column");
    put_basic_comp(slot_btn, "opener", "Button");
    put_basic_comp(slot_btn_text, "opener_text", "Text");
    put_basic_text();
    put_children(slot_btn, btn_kids, 1);
    put_work_palette(bindings);
    put_children(slot_root, root_kids, 2);
}

static void setup_view(bool opened, uint32_t width, uint32_t bindings, const char *query) {
    jui_engine_init(&engine);
    seq = 0;
    failures = 0;
    now_us = 1000000;
    put_catalog(basic_cat, basic_id, 0);
    put_catalog(work_cat, work_id, work_package()->catalog_hash);
    failures += jui_engine_register(&engine, work_package()) != jui_package_ok ? 1 : 0;
    open_surface(width);
    put_parts(bindings);
    data_bool("/open", opened);
    data_text("/query", query);
    data_text("/chosen", "");
    data_kind("/rows", records_value_array);
}

void setup_scene(bool opened, const char *query) {
    setup_view(opened, view_wide, bound_all, query);
}

void setup_wide(bool bind_chosen, uint32_t width, const char *query) {
    setup_view(true, width, bind_chosen ? bound_all : bound_all - 1, query);
}

static uint32_t data_node(const char *path) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, length_of(path)});
}

bool data_flag(const char *path) {
    uint32_t node = data_node(path);
    return node != jui_data_none && jui_data_flag(&engine.data, node);
}

bool data_is_text(const char *path, const char *wanted) {
    uint32_t node = data_node(path);
    JuiBytes got = node != jui_data_none ? jui_data_text(&engine.data, node) : (JuiBytes){0, 0};
    return node != jui_data_none && got.length == strlen(wanted) && memcmp(got.bytes, wanted, got.length) == 0;
}

bool draws_text(const char *wanted) {
    uint32_t len = length_of(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        JuiBytes got = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (engine.frame.draws[i].kind == jui_draw_text && got.length == len && memcmp(got.bytes, wanted, len) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_bytes(const uint8_t *hay, uint32_t hlen, const char *needle) {
    uint32_t nlen = length_of(needle);
    for (uint32_t i = 0; hlen >= nlen && i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) {
            return true;
        }
    }
    return false;
}

uint32_t action_count(const char *last_has) {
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

const JuiDraw *find_draw_text(const char *wanted) {
    uint32_t len = length_of(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        JuiBytes got = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (engine.frame.draws[i].kind == jui_draw_text && got.length == len && memcmp(got.bytes, wanted, len) == 0) {
            return &engine.frame.draws[i];
        }
    }
    return 0;
}

uint32_t count_role(uint32_t role) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        count += engine.frame.a11y_rows.rows[i].role == role ? 1 : 0;
    }
    return count;
}

const JuiA11yRow *find_role(uint32_t role, uint32_t index) {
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

JuiBytes row_name(const JuiA11yRow *row) {
    return jui_frame_text(&engine.frame, row->text_offset, row->text_length);
}

bool bytes_are(JuiBytes got, const char *wanted) {
    uint32_t len = length_of(wanted);
    return got.length == len && memcmp(got.bytes, wanted, len) == 0;
}
