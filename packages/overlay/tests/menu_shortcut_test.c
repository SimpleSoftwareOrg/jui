#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/program.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    overlay_slot = 1,
    overlay_menu_kind = 5,
    overlay_menu_open_slot = 0,
    overlay_menu_item_kind = 6,
    overlay_context_menu_kind = 7,
    item_label_slot = 0,
    item_icon_slot = 1,
    item_shortcut_slot = 2,
    item_action_slot = 4,
    icon_edit_enum = 13,
    icon_print_enum = 38,
    phone_width = 360,
    tight_width = 220,
    phone_height = 500,
    scale_normal = 100,
    scale_large = 200,
    buffer_bytes = 256,
    program_bytes = 128,
    key_code_p = 'p',
    key_context_menu = records_key_named_base + records_named_context_menu
};

typedef struct {
    const char *label;
    int32_t icon;
    const char *shortcut;
} ItemSpec;

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static const char ellipsis[] = "\xE2\x80\xA6";
static const char print_bill[] = "Print the bill";
static const char print_shortcut[] = "Ctrl+Shift+P";
static const char long_bill[] = "Print the bill for every single guest sitting at the patio table";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint32_t sequence;
static JuiHostTheme saved_theme;

static void apply_record(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void start_overlay(uint32_t density, uint32_t scale) {
    sequence = 1;
    saved_theme = jui_host_theme_state();
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale);
    jui_engine_init(&engine);
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = overlay_slot;
    record->catalog_hash = overlay_package()->catalog_hash;
    record->catalog_id = records_writer_tail(&writer, overlay_id, (uint32_t)strlen(overlay_id));
    apply_record(&writer);
    (void)jui_engine_register(&engine, overlay_package());
}

static void open_surface(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = overlay_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_record(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->text_scale = scale;
    apply_record(&writer);
}

static void add_node(uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = overlay_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply_record(&writer);
}

static void set_text_prop(uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->surface = 0;
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_string;
    prop->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply_record(&writer);
}

static void set_number_prop(uint32_t slot, uint32_t key, int32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->surface = 0;
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_number;
    prop->number = value;
    apply_record(&writer);
}

static uint32_t build_action_program(uint8_t *code, const char *name) {
    static const uint8_t key_name[] = "name";
    static RecordsProgramWriter prog;
    uint8_t label[program_bytes];
    uint32_t label_len = (uint32_t)strlen(name);
    memcpy(label, name, label_len);
    records_program_reset(&prog);
    records_program_text(&prog, records_op_string, key_name, 4);
    records_program_text(&prog, records_op_string, label, label_len);
    records_program_emit(&prog, records_op_object, 1, 0);
    return records_program_finish(&prog, code, program_bytes);
}

static void set_action_prop(uint32_t slot, const char *name) {
    uint8_t code[program_bytes];
    uint32_t length = build_action_program(code, name);
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = item_action_slot;
    prop->value = records_value_program;
    prop->flags = records_property_event;
    prop->text = records_writer_tail(&writer, code, length);
    apply_record(&writer);
}

static void set_item(uint32_t slot, const char *name, ItemSpec spec) {
    add_node(slot, overlay_menu_item_kind, name);
    set_text_prop(slot, item_label_slot, spec.label);
    if (spec.icon > 0) {
        set_number_prop(slot, item_icon_slot, spec.icon);
    }
    if (spec.shortcut != 0) {
        set_text_prop(slot, item_shortcut_slot, spec.shortcut);
    }
    set_action_prop(slot, name);
}

static void set_children(const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->surface = 0;
    children->component = 0;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * sizeof kids[0]);
    apply_record(&writer);
}

static void open_menu_flag(void) {
    static const uint8_t path[] = "/o";
    static RecordsProgramWriter prog;
    uint8_t code[program_bytes];
    RecordsWriter writer;
    records_program_reset(&prog);
    records_program_text(&prog, records_op_path, path, 2);
    uint32_t length = records_program_finish(&prog, code, sizeof code);
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->surface = 0;
    prop->component = 0;
    prop->key = overlay_menu_open_slot;
    prop->value = records_value_program;
    prop->text = records_writer_tail(&writer, code, length);
    apply_record(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_boolean;
    write->number = 1;
    write->path = records_writer_tail(&writer, "/o", 2);
    apply_record(&writer);
}

static void send_key(uint32_t code, uint32_t modifiers) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, sequence++);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->time = (uint64_t)sequence * 1000000;
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    apply_record(&writer);
}

static void build_menu_at(uint32_t kind, uint32_t width, uint32_t scale, const ItemSpec *items) {
    uint32_t count = items[1].label != 0 ? 2 : 1;
    uint32_t kids[3] = {1, 2, 3};
    start_overlay(JUI_THEME_DENSITY_TOUCH, scale);
    open_surface(width, phone_height, scale);
    add_node(0, kind, "root");
    add_node(1, overlay_menu_item_kind, "anchor");
    set_text_prop(1, item_label_slot, "More");
    for (uint32_t i = 0; i < count; i++) {
        set_item(2 + i, i == 0 ? "first" : "second", items[i]);
    }
    set_children(kids, count + 1);
    if (kind == overlay_menu_kind) {
        open_menu_flag();
    }
    jui_engine_frame(&engine);
}

static bool has_drawn_text(const char *want) {
    size_t length = strlen(want);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind != jui_draw_text) {
            continue;
        }
        JuiBytes text = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (text.length == length && memcmp(text.bytes, want, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_drawn_prefix_with_ellipsis(const char *prefix) {
    size_t want = strlen(prefix);
    size_t mark = strlen(ellipsis);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind != jui_draw_text) {
            continue;
        }
        JuiBytes text = jui_engine_draw_text(&engine, &engine.frame.draws[i]);
        if (text.length > want + mark && memcmp(text.bytes, prefix, want) == 0 &&
            memcmp(text.bytes + text.length - mark, ellipsis, mark) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_description(const char *want) {
    size_t length = strlen(want);
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        JuiDescription *note = &engine.frame.descriptions[i];
        if (note->length == length && memcmp(engine.frame.text + note->offset, want, length) == 0) {
            return true;
        }
    }
    return false;
}

static void finish_overlay(void) {
    (void)jui_host_theme_restore(&saved_theme);
}

static void large_text_menu_hides_shortcut(ctest_t *test) {
    const ItemSpec items[2] = {{print_bill, icon_print_enum, print_shortcut}, {0, 0, 0}};
    build_menu_at(overlay_menu_kind, tight_width, scale_large, items);
    CHECK(test, has_drawn_text(print_bill));
    CHECK(test, !has_drawn_text(print_shortcut));
    CHECK(test, has_description(print_shortcut));
    finish_overlay();
}

static void normal_text_menu_keeps_shortcut(ctest_t *test) {
    const ItemSpec items[2] = {{"Print", icon_print_enum, "Ctrl+P"}, {0, 0, 0}};
    build_menu_at(overlay_menu_kind, phone_width, scale_normal, items);
    CHECK(test, has_drawn_text("Print"));
    CHECK(test, has_drawn_text("Ctrl+P"));
    finish_overlay();
}

static void words_too_long_alone_ellipsize_without_shortcut(ctest_t *test) {
    const ItemSpec items[2] = {{long_bill, icon_print_enum, print_shortcut}, {0, 0, 0}};
    build_menu_at(overlay_menu_kind, phone_width, scale_large, items);
    CHECK(test, !has_drawn_text(print_shortcut));
    CHECK(test, has_drawn_text(long_bill));
    CHECK(test, !has_drawn_prefix_with_ellipsis(print_bill));
    CHECK(test, has_description(print_shortcut));
    finish_overlay();
}

static void mixed_entries_decide_for_themselves(ctest_t *test) {
    const ItemSpec items[2] = {
        {"Edit", icon_edit_enum, "E"},
        {print_bill, icon_print_enum, print_shortcut}
    };
    build_menu_at(overlay_menu_kind, tight_width, scale_large, items);
    CHECK(test, has_drawn_text("Edit"));
    CHECK(test, has_drawn_text("E"));
    CHECK(test, has_drawn_text(print_bill));
    CHECK(test, !has_drawn_text(print_shortcut));
    finish_overlay();
}

static void large_text_context_menu_hides_shortcut(ctest_t *test) {
    const ItemSpec items[2] = {{print_bill, icon_print_enum, print_shortcut}, {0, 0, 0}};
    build_menu_at(overlay_context_menu_kind, tight_width, scale_large, items);
    engine.focus.keyboard = jui_focus_shown;
    engine.focus.row = engine.frame.row[1];
    send_key(key_context_menu, 0);
    jui_engine_frame(&engine);
    CHECK(test, has_drawn_text(print_bill));
    CHECK(test, !has_drawn_text(print_shortcut));
    CHECK(test, has_description(print_shortcut));
    finish_overlay();
}

static void hidden_shortcut_still_sends_action(ctest_t *test) {
    const ItemSpec items[2] = {{print_bill, icon_print_enum, print_shortcut}, {0, 0, 0}};
    build_menu_at(overlay_menu_kind, tight_width, scale_large, items);
    uint32_t before = engine.action_count;
    CHECK(test, !has_drawn_text(print_shortcut));
    send_key(key_code_p, records_modifier_control | records_modifier_shift);
    CHECK_EQ_U64(test, engine.action_count, before + 1);
    finish_overlay();
}

CTEST_SUITE("menu_shortcut",
            { "large_text_menu_hides_shortcut", large_text_menu_hides_shortcut },
            { "normal_text_menu_keeps_shortcut", normal_text_menu_keeps_shortcut },
            { "words_too_long_alone_ellipsize_without_shortcut", words_too_long_alone_ellipsize_without_shortcut },
            { "mixed_entries_decide_for_themselves", mixed_entries_decide_for_themselves },
            { "large_text_context_menu_hides_shortcut", large_text_context_menu_hides_shortcut },
            { "hidden_shortcut_still_sends_action", hidden_shortcut_still_sends_action })
