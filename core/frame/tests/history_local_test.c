#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"

enum {
    surface_id = 0,
    catalog_id = 1,
    catalog_hash = 0x5eed0581,
    slot_root = 0,
    prop_value = 0,
    buffer_bytes = 2048,
    side = 100,
    page_width = 200,
    page_height = 200,
    kind_local = 0,
    kind_bound = 1
};

static JuiEngine engine;
static _Alignas(8) uint8_t record_buf[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t sequence = 1;
static uint32_t editor_flags;
static bool skip_write;
static bool write_on_change;

static RecordsSpan tail_bytes(const void *bytes, uint32_t length) {
    return records_writer_tail(&writer, bytes, length);
}

static RecordsSpan tail_text(const char *text) {
    return tail_bytes(text, (uint32_t)strlen(text));
}

static void *begin_record(uint32_t kind) {
    records_writer_open(&writer, record_buf, sizeof record_buf, sequence++);
    return records_writer_start(&writer, kind, 0);
}

static void send_record(void) {
    uint32_t length = records_writer_finish(&writer);
    (void)jui_engine_apply(&engine, (JuiBytes){record_buf, length});
}

static SdkSize field_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(side, side) : 0;
}

static void local_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_editor(node, sdk_ref_local, editor_flags);
    sdk_focus(node, point, size);
}

static void bound_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_editor(node, prop_value, editor_flags);
    sdk_focus(node, point, size);
}

static uint32_t local_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_text) {
        return sdk_text_edit(node, sdk_ref_local, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
    }
    if (kind == sdk_event_change && !skip_write) {
        sdk_write_text(node, prop_value, sdk_ref_local);
        return 1;
    }
    return 0;
}

static uint32_t bound_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_text) {
        return sdk_text_edit(node, prop_value, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
    }
    if (kind == sdk_event_change && write_on_change) {
        sdk_write_text(node, prop_value, prop_value);
        return 1;
    }
    return 0;
}

static const SdkComponent components[] = {
    [kind_local] = {0, field_measure, local_paint, local_event, 0},
    [kind_bound] = {0, field_measure, bound_paint, bound_event, 0},
};

static const SdkPackage package = {
    .abi_hash = sdk_abi_hash,
    .catalog_hash = catalog_hash,
    .component_count = sizeof components / sizeof components[0],
    .components = components,
};

static void set_binding(const char *path) {
    uint8_t program[128];
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    RecordsProperty *rec = begin_record(records_kind_property);
    rec->surface = surface_id;
    rec->component = slot_root;
    rec->key = prop_value;
    rec->value = records_value_program;
    rec->text = tail_bytes(program, records_program_finish(&prog, program, sizeof program));
    send_record();
}

static void data_text(const char *path, const char *value) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->surface = surface_id;
    rec->value = records_value_string;
    rec->path = tail_text(path);
    rec->text = tail_text(value);
    send_record();
}

static void open_surface(void) {
    RecordsCatalog *cat = begin_record(records_kind_catalog);
    cat->catalog = catalog_id;
    cat->catalog_hash = catalog_hash;
    cat->catalog_id = tail_text("https://example.org/history_local.json");
    send_record();
    RecordsSurfaceCreate *surf = begin_record(records_kind_surface_create);
    surf->surface_id = tail_text("main");
    send_record();
    RecordsViewport *view = begin_record(records_kind_viewport);
    view->width = page_width;
    view->height = page_height;
    view->scale = 1024;
    send_record();
}

static void send_key(uint32_t code, uint32_t modifiers) {
    RecordsKey *rec = begin_record(records_kind_key);
    rec->phase = records_key_down;
    rec->code = code;
    rec->modifiers = modifiers;
    send_record();
}

static void setup_field(uint32_t type, uint32_t flags) {
    editor_flags = flags;
    skip_write = false;
    write_on_change = false;
    jui_engine_init(&engine);
    sequence = 1;
    open_surface();
    RecordsComponent *comp = begin_record(records_kind_component);
    comp->surface = surface_id;
    comp->component = slot_root;
    comp->catalog = catalog_id;
    comp->type = type;
    comp->component_id = tail_text("root");
    send_record();
    set_binding("/v");
    data_text("/v", "");
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
    send_key(records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
}

static void send_text(const char *text) {
    RecordsText *rec = begin_record(records_kind_text);
    rec->phase = records_text_commit;
    rec->text = tail_text(text);
    rec->cursor_start = (uint32_t)strlen(text);
    rec->cursor_end = rec->cursor_start;
    send_record();
}

static bool value_is(const char *expected) {
    uint32_t root = jui_data_root(&engine.data, surface_id);
    uint32_t node = jui_data_find(&engine.data, root, (JuiBytes){(const uint8_t *)"/v", 2});
    if (node == jui_data_none || jui_data_kind(&engine.data, node) != jui_kind_string) {
        return false;
    }
    JuiBytes got = jui_data_text(&engine.data, node);
    uint32_t want = (uint32_t)strlen(expected);
    return got.length == want && memcmp(got.bytes, expected, want) == 0;
}

static void local_typing_and_erasing_group(ctest_t *test) {
    setup_field(kind_local, 0);
    send_text("1");
    send_text("2");
    send_text("3");
    CHECK(test, value_is("123"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, value_is(""));
    CHECK(test, jui_frame_redo(&engine, surface_id));
    CHECK(test, value_is("123"));
    send_key(records_key_named_base + records_named_backspace, 0);
    send_key(records_key_named_base + records_named_backspace, 0);
    CHECK(test, value_is("1"));
    CHECK(test, jui_frame_undo(&engine, surface_id));
    CHECK(test, value_is("123"));
}

static void skipped_change_clears_hint(ctest_t *test) {
    setup_field(kind_local, 0);
    send_text("1");
    send_text("2");
    skip_write = true;
    send_text("3");
    CHECK_EQ_U64(test, engine.history.hint, jui_change_other);
    CHECK_EQ_U64(test, engine.history.hint_caret, UINT32_MAX);
}

static void unchanged_local_store_clears_hint(ctest_t *test) {
    setup_field(kind_local, 0);
    engine.history.hint = jui_change_typing;
    engine.history.hint_caret = 0;
    send_key(records_key_named_base + records_named_backspace, 0);
    CHECK_EQ_U64(test, engine.history.hint, jui_change_other);
    CHECK_EQ_U64(test, engine.history.hint_caret, UINT32_MAX);
}

static void masked_local_keeps_no_caret(ctest_t *test) {
    setup_field(kind_local, sdk_editor_masked);
    send_text("1");
    CHECK_EQ_U64(test, engine.history.caret, UINT32_MAX);
    CHECK_EQ_U64(test, engine.history.hint, jui_change_other);
}

static void bound_settled_keeps_no_caret(ctest_t *test) {
    setup_field(kind_bound, 0);
    write_on_change = true;
    send_text("a");
    CHECK_EQ_U64(test, engine.history.caret, UINT32_MAX);
}

CTEST_SUITE("history_local",
            {"local_typing_and_erasing_group", local_typing_and_erasing_group},
            {"skipped_change_clears_hint", skipped_change_clears_hint},
            {"unchanged_local_store_clears_hint", unchanged_local_store_clears_hint},
            {"masked_local_keeps_no_caret", masked_local_keeps_no_caret},
            {"bound_settled_keeps_no_caret", bound_settled_keeps_no_caret})
