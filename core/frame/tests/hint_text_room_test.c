#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"

enum {
    surface_id = 0,
    catalog_id = 1,
    catalog_hash = 0x5eed0580,
    slot_root = 0,
    slot_pad = 1,
    slot_target = 2,
    prop_first = 0,
    prop_second = 1,
    chunk_bytes = 2000,
    whole_text_bytes = jui_frame_text_bytes - 3,
    buffer_bytes = 4096,
    side = 10,
    page_width = 200,
    page_height = 200
};

static JuiEngine engine;
static _Alignas(8) uint8_t record_buf[buffer_bytes];
static RecordsWriter writer;
static RecordsProgramWriter prog;
static uint32_t sequence = 1;
static char pad_text[chunk_bytes + 1];
static uint32_t chunk_count;
static const char *format_text;
static uint32_t format_len;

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

static SdkSize box_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(side, side) : 0;
}

static void pad_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    for (uint32_t i = 0; i < chunk_count; i++) {
        sdk_a11y_description(node, prop_first);
    }
    sdk_a11y_description(node, prop_second);
}

static void target_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    sdk_a11y_hint(node, 0, node, prop_first);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < format_len; i++) {
        (void)sdk_scratch_put((uint8_t)format_text[i]);
    }
    sdk_a11y_hint(node, 0, node, sdk_ref_scratch);
    sdk_a11y(node, sdk_role_textbox, sdk_slot_count);
}

static const SdkComponent components[] = {
    {0, box_measure, pad_paint, 0, 0},
    {0, box_measure, target_paint, 0, 0},
};
static const SdkPackage package = {
    .abi_hash = sdk_abi_hash,
    .catalog_hash = catalog_hash,
    .component_count = 2,
    .components = components,
};

static void set_catalog(void) {
    RecordsCatalog *cat = begin_record(records_kind_catalog);
    cat->catalog = catalog_id;
    cat->catalog_hash = catalog_hash;
    cat->catalog_id = tail_text("https://example.org/hint_room.json");
    send_record();
}

static void set_typed(uint32_t slot, uint32_t type) {
    RecordsComponent *rec = begin_record(records_kind_component);
    rec->surface = surface_id;
    rec->component = slot;
    rec->catalog = catalog_id;
    rec->type = type;
    rec->component_id = tail_text(type == 0 ? "pad" : "target");
    send_record();
}

static void set_slot_bound(uint32_t slot, uint32_t prop, const char *path) {
    uint8_t program[256];
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    RecordsProperty *rec = begin_record(records_kind_property);
    rec->surface = surface_id;
    rec->component = slot;
    rec->key = prop;
    rec->value = records_value_program;
    rec->text = tail_bytes(program, records_program_finish(&prog, program, sizeof program));
    send_record();
}

static void set_data_text(const char *path, const char *text) {
    RecordsDataWrite *rec = begin_record(records_kind_data_write);
    rec->surface = surface_id;
    rec->value = records_value_string;
    rec->path = tail_text(path);
    rec->text = tail_text(text);
    send_record();
}

static void set_root(void) {
    uint32_t children[] = {slot_pad, slot_target};
    RecordsComponent *rec = begin_record(records_kind_component);
    rec->surface = surface_id;
    rec->component = slot_root;
    rec->type = RECORDS_NONE;
    rec->component_id = tail_text("root");
    rec->type_name = tail_text("Column");
    send_record();
    RecordsChildren *list = begin_record(records_kind_children);
    list->surface = surface_id;
    list->component = slot_root;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = 2;
    list->key_name = tail_text("children");
    list->list = tail_bytes(children, sizeof children);
    send_record();
}

static void setup_surface(void) {
    set_catalog();
    RecordsSurfaceCreate *surf = begin_record(records_kind_surface_create);
    surf->surface_id = tail_text("main");
    send_record();
    RecordsViewport *view = begin_record(records_kind_viewport);
    view->width = page_width;
    view->height = page_height;
    view->scale = 1024;
    send_record();
    set_root();
    set_typed(slot_pad, 0);
    set_typed(slot_target, 1);
}

static void run_case(const char *hint, const char *format, uint32_t room_after_hint) {
    jui_engine_init(&engine);
    sequence = 1;
    memset(pad_text, 'p', chunk_bytes);
    pad_text[chunk_bytes] = 0;
    format_text = format;
    format_len = (uint32_t)strlen(format);
    uint32_t pad_bytes = whole_text_bytes - room_after_hint - format_len - (uint32_t)strlen(hint);
    chunk_count = pad_bytes / chunk_bytes;
    setup_surface();
    set_data_text("/chunk", pad_text);
    pad_text[pad_bytes % chunk_bytes] = 0;
    set_data_text("/rem", pad_text);
    set_data_text("/hint", hint);
    set_slot_bound(slot_pad, prop_first, "/chunk");
    set_slot_bound(slot_pad, prop_second, "/rem");
    set_slot_bound(slot_target, prop_first, "/hint");
    (void)jui_engine_register(&engine, &package);
    memset(engine.frame.text, 'Z', sizeof engine.frame.text);
    jui_engine_frame(&engine);
}

static const JuiDescription *target_description(void) {
    uint32_t node = slot_target;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        node = engine.frame.a11y[i].role == sdk_role_textbox ? engine.frame.a11y[i].node : node;
    }
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        if (engine.frame.descriptions[i].node == node) {
            return &engine.frame.descriptions[i];
        }
    }
    return 0;
}

static const JuiA11y *target_entry(void) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].role == sdk_role_textbox) {
            return &engine.frame.a11y[i];
        }
    }
    return 0;
}

static bool desc_is(const JuiDescription *desc, const char *want) {
    uint32_t len = (uint32_t)strlen(want);
    return desc != 0 && desc->length == len && memcmp(engine.frame.text + desc->offset, want, len) == 0;
}

static void exact_fit_keeps_hint_and_format(ctest_t *test) {
    run_case("Hint", "abc", 5);
    const JuiDescription *desc = target_description();
    const JuiA11y *entry = target_entry();
    CHECK(test, desc_is(desc, "Hint. abc"));
    CHECK_EQ_U64(test, engine.frame.text_used, whole_text_bytes);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) == 0);
}

static void three_bytes_short_keeps_hint_only(ctest_t *test) {
    run_case("Hint", "abc", 3);
    const JuiDescription *desc = target_description();
    const JuiA11y *entry = target_entry();
    CHECK(test, desc != 0 && desc->offset + desc->length <= engine.frame.text_used);
    CHECK(test, desc_is(desc, "Hint"));
    CHECK_EQ_U64(test, engine.frame.text_used, whole_text_bytes - 3);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
    CHECK(test, (engine.frame.losses & (1u << jui_limit_text)) != 0);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) != 0);
}

static void one_byte_short_keeps_hint_only(ctest_t *test) {
    run_case("Hint", "a\xC3\xA4", 4);
    const JuiDescription *desc = target_description();
    const JuiA11y *entry = target_entry();
    CHECK(test, desc != 0 && desc->offset + desc->length <= engine.frame.text_used);
    CHECK(test, desc_is(desc, "Hint"));
    CHECK_EQ_U64(test, engine.frame.text_used, whole_text_bytes - 4);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) != 0);
}

static void zero_room_refuses_once(ctest_t *test) {
    run_case("Hint.", "ab", 0);
    const JuiDescription *desc = target_description();
    const JuiA11y *entry = target_entry();
    CHECK(test, desc != 0 && desc->offset + desc->length <= engine.frame.text_used);
    CHECK(test, desc_is(desc, "Hint."));
    CHECK_EQ_U64(test, engine.frame.text_used, whole_text_bytes);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
    CHECK(test, (engine.frame.losses & (1u << jui_limit_text)) != 0);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) != 0);
}

CTEST_SUITE("hint_text_room",
            {"exact_fit_keeps_hint_and_format", exact_fit_keeps_hint_and_format},
            {"three_bytes_short_keeps_hint_only", three_bytes_short_keeps_hint_only},
            {"one_byte_short_keeps_hint_only", one_byte_short_keeps_hint_only},
            {"zero_room_refuses_once", zero_room_refuses_once})
