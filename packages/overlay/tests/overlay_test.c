#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"
#include "records/program.h"

enum {
    overlay_slot = 1,
    overlay_components = 8,
    overlay_menu_kind = 5,
    overlay_menu_open_slot = 0,
    overlay_menu_item_kind = 6,
    overlay_menu_item_label_slot = 0,
    overlay_menu_item_icon_slot = 1,
    overlay_menu_item_shortcut_slot = 2,
    overlay_toast_kind = 4,
    overlay_toast_open_slot = 2,
    icon_account_index = 0,
    icon_warning_index = 58,
    icon_local_bar_index = 62,
    icon_warning_enum = 59,
    icon_local_bar_enum = 60,
    icon_unknown_enum = 61,
    buffer_bytes = 256,
    program_bytes = 64
};

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = overlay_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, overlay_id, (uint32_t)strlen(overlay_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = overlay_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, overlay_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_overlay_to_its_catalog(ctest_t *test) {
    announce(overlay_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, overlay_package()), jui_package_ok);
    CHECK(test, engine.packages[overlay_slot] == overlay_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(overlay_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, overlay_package()), jui_package_catalog);
    CHECK(test, engine.packages[overlay_slot] == 0);
}

static void apply_buffer(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void send_viewport(uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 400;
    viewport->height = 300;
    viewport->scale = jui_scale_unit;
    apply_buffer(&writer);
}

static void send_icon_property(uint32_t seq, int32_t icon) {
    if (icon < 0) {
        return;
    }
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *mark = records_writer_start(&writer, records_kind_property, 0);
    mark->key = overlay_menu_item_icon_slot;
    mark->value = records_value_number;
    mark->number = icon;
    apply_buffer(&writer);
}

static void paint_menu_item(int32_t icon) {
    RecordsWriter writer;
    announce(overlay_package()->catalog_hash);
    (void)jui_engine_register(&engine, overlay_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = overlay_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_buffer(&writer);
    send_viewport(3);
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->catalog = overlay_slot;
    component->type = overlay_menu_item_kind;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply_buffer(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, 5);
    RecordsProperty *label = records_writer_start(&writer, records_kind_property, 0);
    label->key = overlay_menu_item_label_slot;
    label->value = records_value_string;
    label->text = records_writer_tail(&writer, "Bar", 3);
    apply_buffer(&writer);
    send_icon_property(6, icon);
    jui_engine_frame(&engine);
}

static void check_drawn_icon(ctest_t *test, int32_t icon, bool expects, uint32_t expected) {
    paint_menu_item(icon);
    uint32_t found = 0;
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_icon) {
            found++;
            drawn = engine.frame.draws[i].style >> sdk_pack_shift;
        }
    }
    CHECK_EQ_U64(test, found, expects ? 1 : 0);
    CHECK(test, !expects || drawn == expected);
}

static void menu_item_signs_map_to_the_icon_font(ctest_t *test) {
    check_drawn_icon(test, icon_local_bar_enum, true, icon_local_bar_index);
    check_drawn_icon(test, icon_warning_enum, true, icon_warning_index);
    check_drawn_icon(test, 1, true, icon_account_index);
    check_drawn_icon(test, -1, false, 0);
    check_drawn_icon(test, 0, false, 0);
    check_drawn_icon(test, icon_unknown_enum, false, 0);
}

static void add_menu_part(uint32_t seq, uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = overlay_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply_buffer(&writer);
}

static void bind_flag_path(uint32_t seq, uint32_t slot, uint32_t key) {
    static const uint8_t path[] = "/o";
    static RecordsProgramWriter writer_program;
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&writer_program);
    records_program_text(&writer_program, records_op_path, path, 2);
    uint32_t length = records_program_finish(&writer_program, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->text = records_writer_tail(&writer, program, length);
    apply_buffer(&writer);
}

static void bind_open_path(uint32_t seq) {
    bind_flag_path(seq, 0, overlay_menu_open_slot);
}

static void set_menu_children(uint32_t seq) {
    const uint32_t kids[] = {1, 2};
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->surface = 0;
    children->component = 0;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, (uint32_t)sizeof kids);
    apply_buffer(&writer);
}

static void write_open_flag(uint32_t seq, bool open) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_boolean;
    write->number = open ? 1 : 0;
    write->path = records_writer_tail(&writer, "/o", 2);
    apply_buffer(&writer);
}

static void start_surface(void) {
    RecordsWriter writer;
    announce(overlay_package()->catalog_hash);
    (void)jui_engine_register(&engine, overlay_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = overlay_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_buffer(&writer);
    send_viewport(3);
}

static void menu_losing_focus_leaves_history_alone(ctest_t *test) {
    start_surface();
    add_menu_part(4, 0, overlay_menu_kind, "root");
    add_menu_part(5, 1, overlay_menu_item_kind, "anchor");
    add_menu_part(6, 2, overlay_menu_item_kind, "item");
    set_menu_children(7);
    bind_open_path(8);
    write_open_flag(9, true);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    engine.focus.keyboard = jui_focus_shown;
    engine.focus.row = engine.frame.row[2];
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    engine.focus.row = jui_row_none;
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
    CHECK_EQ_U64(test, engine.history.count, 0);
    CHECK_EQ_U64(test, engine.history.done, 0);
    CHECK(test, !jui_frame_undo(&engine, 0));
}

static void send_shortcut_property(uint32_t seq, const char *shortcut) {
    if (shortcut == 0) {
        return;
    }
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *mark = records_writer_start(&writer, records_kind_property, 0);
    mark->key = overlay_menu_item_shortcut_slot;
    mark->value = records_value_string;
    mark->text = records_writer_tail(&writer, shortcut, (uint32_t)strlen(shortcut));
    apply_buffer(&writer);
}

static void paint_item_shortcut(const char *shortcut) {
    paint_menu_item(-1);
    send_shortcut_property(7, shortcut);
    jui_engine_frame(&engine);
}

static void menu_item_shortcut_description_skips_empty(ctest_t *test) {
    paint_item_shortcut(0);
    CHECK_EQ_U64(test, engine.frame.description_count, 0);
    paint_item_shortcut("");
    CHECK_EQ_U64(test, engine.frame.description_count, 0);
    paint_item_shortcut("Ctrl+C");
    CHECK_EQ_U64(test, engine.frame.description_count, 1);
    JuiDescription *note = &engine.frame.descriptions[0];
    CHECK_EQ_U64(test, note->length, strlen("Ctrl+C"));
    CHECK(test, memcmp(engine.frame.text + note->offset, "Ctrl+C", note->length) == 0);
}

static void mouse_drag_keeps_toast_open(ctest_t *test) {
    start_surface();
    add_menu_part(4, 0, overlay_toast_kind, "root");
    bind_flag_path(5, 0, overlay_toast_open_slot);
    write_open_flag(6, true);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    const SdkComponent *toast = &overlay_package()->components[overlay_toast_kind];
    engine.focus.hover_row = engine.frame.row[0];
    engine.focus.hover_item = engine.frame.item[0];
    (void)toast->event(0, sdk_event_press, sdk_point(100, 20));
    (void)toast->event(0, sdk_event_drag, sdk_point(280, 20));
    (void)toast->event(0, sdk_event_release, sdk_point(280, 20) | 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    engine.focus.hover_row = jui_row_none;
    (void)toast->event(0, sdk_event_press, sdk_point(100, 20));
    (void)toast->event(0, sdk_event_drag, sdk_point(280, 20));
    (void)toast->event(0, sdk_event_release, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

static void set_menu_open(uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *open = records_writer_start(&writer, records_kind_property, 0);
    open->surface = 0;
    open->component = 0;
    open->key = overlay_menu_open_slot;
    open->value = records_value_boolean;
    open->number = 1;
    apply_buffer(&writer);
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return sdk_node_none;
}

static void start_menu_with_toast(void) {
    static const uint32_t kids[] = {1, 2, 3, 4, 5};
    static const char *const names[] = {"a", "b", "c", "d"};
    RecordsWriter writer;
    start_surface();
    add_menu_part(4, 0, overlay_menu_kind, "root");
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        add_menu_part(5 + i, 1 + i, overlay_menu_item_kind, names[i]);
    }
    add_menu_part(9, 5, overlay_toast_kind, "toast");
    records_writer_open(&writer, buffer, buffer_bytes, 10);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->list = records_writer_tail(&writer, kids, (uint32_t)sizeof kids);
    children->template = RECORDS_NONE;
    apply_buffer(&writer);
    set_menu_open(11);
    bind_flag_path(12, 5, overlay_toast_open_slot);
    write_open_flag(13, true);
}

static void kept_words_full_keeps_toast_open_on_small_drag(ctest_t *test) {
    start_menu_with_toast();
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        uint32_t node = node_of(i + 1);
        CHECK(test, node != sdk_node_none);
        CHECK_EQ_U64(test, sdk_set_word(node, 0, i + 1), 1);
    }
    uint32_t toast_node = node_of(5);
    CHECK(test, toast_node != sdk_node_none);
    uint32_t overlays = engine.frame.overlay_count;
    engine.focus.hover_row = jui_row_none;
    const SdkComponent *toast = &overlay_package()->components[overlay_toast_kind];
    (void)toast->event(toast_node, sdk_event_press, sdk_point(100, 20));
    (void)toast->event(toast_node, sdk_event_drag, sdk_point(101, 20));
    (void)toast->event(toast_node, sdk_event_release, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, overlays);
    CHECK_EQ_U64(test, sdk_number(node_of(5), overlay_toast_open_slot), 1);
}

CTEST_SUITE("overlay",
            { "menu_item_signs_map_to_the_icon_font", menu_item_signs_map_to_the_icon_font },
            { "menu_item_shortcut_description_skips_empty", menu_item_shortcut_description_skips_empty },
            { "menu_losing_focus_leaves_history_alone", menu_losing_focus_leaves_history_alone },
            { "mouse_drag_keeps_toast_open", mouse_drag_keeps_toast_open },
            { "kept_words_full_keeps_toast_open_on_small_drag", kept_words_full_keeps_toast_open_on_small_drag },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_overlay_to_its_catalog", the_core_binds_overlay_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused })
