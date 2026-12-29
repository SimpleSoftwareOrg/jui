#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/identity.h"
#include "core/host/host.h"
#include "records/program.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    overlay_slot = 1,
    overlay_dialog_kind = 0,
    overlay_popover_kind = 2,
    overlay_tooltip_kind = 3,
    overlay_menu_kind = 5,
    overlay_menu_item_kind = 6,
    win_width = 400,
    win_height = 300,
    buffer_bytes = 512,
    program_bytes = 128,
    node_root = 0,
    node_row = 1,
    node_label = 2,
    node_tip = 3,
    node_child = 4,
    node_btn_a = 5,
    node_btn_a_t = 6,
    node_btn_b = 7,
    node_btn_b_t = 8,
    node_extra = 9,
    node_extra_t = 10,
    node_dialog = 11,
    node_inner = 12
};

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static const char tip_words[] = "You get it back at the door";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static uint32_t sequence;
static JuiHostTheme saved_theme;
static uint32_t last_actions;
static RecordsProgramWriter prog_writer;

static void apply_record(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static RecordsSpan tail_text(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, (uint32_t)strlen(text));
}

static void open_record(RecordsWriter *writer) {
    sequence++;
    records_writer_open(writer, buffer, buffer_bytes, sequence);
}

static void begin_session(uint32_t family, uint32_t density) {
    RecordsWriter writer;
    sequence = 0;
    last_actions = 0;
    saved_theme = jui_host_theme_state();
    (void)jui_host_theme(family, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100);
    jui_engine_init(&engine);
    open_record(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = overlay_slot;
    catalog->catalog_hash = overlay_package()->catalog_hash;
    catalog->catalog_id = tail_text(&writer, overlay_id);
    apply_record(&writer);
    (void)jui_engine_register(&engine, overlay_package());
    open_record(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface_id = tail_text(&writer, "main");
    apply_record(&writer);
    open_record(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = win_width;
    viewport->height = win_height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer);
}

static void end_session(void) {
    (void)jui_host_theme_restore(&saved_theme);
}

static void add_node(uint32_t slot, uint32_t type, const char *name, const char *type_name) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsComponent *comp = records_writer_start(&writer, records_kind_component, 0);
    comp->component = slot;
    comp->catalog = type_name == 0 ? overlay_slot : 0;
    comp->type_name = type_name == 0 ? (RecordsSpan){0, 0} : tail_text(&writer, type_name);
    comp->type = type_name == 0 ? type : 0;
    comp->component_id = tail_text(&writer, name);
    apply_record(&writer);
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * 4u);
    apply_record(&writer);
}

static void set_text(uint32_t slot, uint32_t key, const char *key_name, const char *value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_string;
    if (key_name != 0) {
        prop->key_name = tail_text(&writer, key_name);
    }
    prop->text = tail_text(&writer, value);
    apply_record(&writer);
}

static void set_bool(uint32_t slot, uint32_t key, uint32_t value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_boolean;
    prop->number = value != 0 ? 1 : 0;
    apply_record(&writer);
}

static void prog_text(uint32_t code, const char *text) {
    uint8_t bytes[program_bytes];
    uint32_t length = (uint32_t)strlen(text);
    memcpy(bytes, text, length);
    records_program_text(&prog_writer, code, bytes, length);
}

static void set_prog(uint32_t slot, uint32_t key, const char *key_name, uint32_t flags) {
    uint8_t code[program_bytes];
    uint32_t length = records_program_finish(&prog_writer, code, sizeof code);
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = key;
    prop->key_name = tail_text(&writer, key_name);
    prop->value = records_value_program;
    prop->flags = flags;
    prop->text = records_writer_tail(&writer, code, length);
    apply_record(&writer);
}

static void set_action(uint32_t slot, const char *name) {
    records_program_reset(&prog_writer);
    prog_text(records_op_string, "name");
    prog_text(records_op_string, name);
    records_program_emit(&prog_writer, records_op_object, 1, 0);
    set_prog(slot, 1, "action", records_property_event);
}

static void set_path_bool(const char *path, uint32_t value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_boolean;
    write->number = value != 0 ? 1 : 0;
    write->path = tail_text(&writer, path);
    apply_record(&writer);
}

static void set_checks_path(uint32_t slot, const char *path) {
    records_program_reset(&prog_writer);
    prog_text(records_op_path, path);
    set_prog(slot, 2, "checks", 0);
    RecordsWriter writer;
    open_record(&writer);
    RecordsDataWrite *arr = records_writer_start(&writer, records_kind_data_write, 0);
    arr->value = records_value_array;
    arr->path = tail_text(&writer, path);
    apply_record(&writer);
}

static void add_button(uint32_t slot, uint32_t text_slot, const char *label, const char *action) {
    add_node(slot, 0, label, "Button");
    add_node(text_slot, 0, "btn_t", "Text");
    set_text(text_slot, 0, "text", label);
    set_children(slot, &text_slot, 1);
    set_action(slot, action);
}

static void add_tip(uint32_t slot, const char *name, uint32_t child) {
    add_node(slot, overlay_tooltip_kind, name, 0);
    set_text(slot, 0, 0, tip_words);
    set_children(slot, &child, 1);
}

static void add_icon(uint32_t slot, const char *icon_name) {
    add_node(slot, 0, icon_name, "Icon");
    set_text(slot, 0, "name", icon_name);
}

static void send_pointer(uint32_t phase, uint32_t buttons, SdkPoint where, uint64_t time) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = phase;
    pointer->buttons = buttons;
    pointer->pos_x = (int32_t)(sdk_left(where) * jui_pointer_unit);
    pointer->pos_y = (int32_t)(sdk_top(where) * jui_pointer_unit);
    pointer->time = time;
    apply_record(&writer);
}

static void send_frame(uint64_t time) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsFrame *frame = records_writer_start(&writer, records_kind_frame, 0);
    frame->time = time;
    apply_record(&writer);
}

static void send_key(uint32_t code) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    key->time = (uint64_t)sequence * 1000000u;
    apply_record(&writer);
}

static void send_a11y_dismiss(uint32_t identity) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsA11yAction *act = records_writer_start(&writer, records_kind_a11y_action, 0);
    act->action = records_a11y_dismiss;
    act->node = identity;
    apply_record(&writer);
}

static uint32_t frame_node_of(uint32_t component_slot) {
    uint32_t row = jui_component_row(&engine.tables, component_slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return jui_row_none;
}

static bool has_box(uint32_t slot, uint32_t wanted) {
    uint32_t node = frame_node_of(slot);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1u);
        if (draw->kind == jui_draw_rect && box == wanted && draw->node == node) {
            return true;
        }
    }
    return false;
}

static uint32_t target_index_of(uint32_t slot) {
    uint32_t node = frame_node_of(slot);
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        if (engine.frame.targets[i].node == node) {
            return i;
        }
    }
    return jui_row_none;
}

static bool tip_expanded(uint32_t tip_slot) {
    uint32_t node = frame_node_of(tip_slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return (engine.frame.a11y[i].flags & sdk_a11y_expanded) != 0;
        }
    }
    return false;
}

static uint32_t drain_actions(void) {
    uint32_t count = engine.action_count - last_actions;
    last_actions = engine.action_count;
    return count;
}

static void hold_at(uint32_t pos_x, uint32_t pos_y) {
    uint64_t base = (uint64_t)(sequence + 1) * 1000000u;
    send_pointer(records_pointer_down, records_button_touch, sdk_point(pos_x, pos_y), base);
    send_pointer(records_pointer_move, records_button_touch, sdk_point(pos_x, pos_y), base + 600000u);
    send_frame(base + 600000u);
    send_pointer(records_pointer_up, records_button_touch, sdk_point(pos_x, pos_y), base + 616000u);
    jui_engine_frame(&engine);
}

static void tap_at(uint32_t pos_x, uint32_t pos_y) {
    uint64_t base = (uint64_t)(sequence + 1) * 1000000u;
    send_pointer(records_pointer_down, records_button_touch, sdk_point(pos_x, pos_y), base);
    send_pointer(records_pointer_up, records_button_touch, sdk_point(pos_x, pos_y), base + 16000u);
    jui_engine_frame(&engine);
}

static void icon_hover_focus_escape(ctest_t *test) {
    const uint32_t kids[] = {node_label, node_tip};
    const uint32_t root_kid = node_row;
    begin_session(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    add_node(node_root, 0, "root", "Column");
    add_node(node_row, 0, "row", "Row");
    add_node(node_label, 0, "lbl", "Text");
    set_text(node_label, 0, "text", "Deposit");
    add_icon(node_child, "info");
    add_tip(node_tip, "tip", node_child);
    set_children(node_row, kids, 2);
    set_children(node_root, &root_kid, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 1);
    JuiRect rect = engine.frame.targets[0].rect;
    send_pointer(records_pointer_move, 0, sdk_point(sdk_left(rect.point) + 4, sdk_top(rect.point) + 4), 1000000u);
    jui_engine_frame(&engine);
    CHECK(test, has_box(node_tip, sdk_box_card));
    send_pointer(records_pointer_move, 0, sdk_point(350, 250), 2000000u);
    jui_engine_frame(&engine);
    CHECK(test, !has_box(node_tip, sdk_box_card));
    send_key(records_key_named_base + records_named_tab);
    jui_engine_frame(&engine);
    CHECK(test, has_box(node_tip, sdk_box_card) && has_box(node_tip, sdk_box_focus_ring));
    send_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, !has_box(node_tip, sdk_box_card));
    end_session();
}

static void touch_expand_and_dismiss(ctest_t *test) {
    const uint32_t families[] = {JUI_THEME_ID_ANT, JUI_THEME_ID_MATERIAL};
    for (uint32_t i = 0; i < 2; i++) {
        const uint32_t kids[] = {node_label, node_tip};
        const uint32_t root_kid = node_row;
        begin_session(families[i], JUI_THEME_DENSITY_TOUCH);
        add_node(node_root, 0, "root", "Column");
        add_node(node_row, 0, "row", "Row");
        add_node(node_label, 0, "lbl", "Text");
        set_text(node_label, 0, "text", "Deposit");
        add_icon(node_child, "info");
        add_tip(node_tip, "tip", node_child);
        set_children(node_row, kids, 2);
        set_children(node_root, &root_kid, 1);
        jui_engine_frame(&engine);
        uint32_t icon_node = frame_node_of(node_child);
        CHECK(test, sdk_height(engine.frame.size[frame_node_of(node_tip)]) < 44);
        hold_at(sdk_left(engine.frame.point[icon_node]) - 4, sdk_top(engine.frame.point[icon_node]) + 4);
        CHECK(test, has_box(node_tip, sdk_box_card) && tip_expanded(node_tip));
        tap_at(sdk_left(engine.frame.point[icon_node]) + 4, sdk_top(engine.frame.point[icon_node]) + 4);
        CHECK(test, !has_box(node_tip, sdk_box_card));
        hold_at(sdk_left(engine.frame.point[icon_node]) + 4, sdk_top(engine.frame.point[icon_node]) + 4);
        CHECK(test, tip_expanded(node_tip));
        send_a11y_dismiss(jui_frame_identity(&engine.frame, frame_node_of(node_tip)));
        jui_engine_frame(&engine);
        CHECK(test, !has_box(node_tip, sdk_box_card));
        end_session();
    }
}

static void neighbor_buttons_keep_every_pixel(ctest_t *test) {
    const uint32_t kids[] = {node_btn_a, node_tip, node_btn_b};
    const uint32_t root_kid = node_row;
    begin_session(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_TOUCH);
    add_node(node_root, 0, "root", "Column");
    add_node(node_row, 0, "row", "Row");
    add_button(node_btn_a, node_btn_a_t, "Before", "before");
    add_icon(node_child, "info");
    add_tip(node_tip, "tip", node_child);
    add_button(node_btn_b, node_btn_b_t, "After", "after");
    set_children(node_row, kids, 3);
    set_children(node_root, &root_kid, 1);
    jui_engine_frame(&engine);
    JuiRect rect_a = engine.frame.targets[target_index_of(node_btn_a)].rect;
    JuiRect rect_b = engine.frame.targets[target_index_of(node_btn_b)].rect;
    tap_at(sdk_left(rect_a.point) + sdk_width(rect_a.size) - 1, sdk_top(rect_a.point) + 8);
    CHECK_EQ_U64(test, drain_actions(), 1);
    tap_at(sdk_left(rect_b.point), sdk_top(rect_b.point) + 8);
    CHECK_EQ_U64(test, drain_actions(), 1);
    end_session();
}

static void nested_button_row_and_wrappers(ctest_t *test) {
    const uint32_t root_kids[] = {node_btn_a, node_tip, node_extra};
    const uint32_t row_kids[] = {node_btn_b, node_inner};
    const uint32_t btn_kid = node_label;
    begin_session(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    add_node(node_root, 0, "root", "Column");
    add_icon(node_child, "help");
    add_tip(node_label, "tip_in", node_child);
    add_node(node_btn_a, 0, "btn_in", "Button");
    set_children(node_btn_a, &btn_kid, 1);
    set_action(node_btn_a, "help");
    add_node(node_row, 0, "pair", "Row");
    add_button(node_btn_b, node_btn_b_t, "One", "one");
    add_button(node_inner, node_btn_a_t, "Two", "two");
    set_children(node_row, row_kids, 2);
    add_tip(node_tip, "tip_row", node_row);
    add_icon(node_extra_t, "info");
    add_tip(node_dialog, "tip_i2", node_extra_t);
    add_tip(node_extra, "tip_outer", node_dialog);
    set_children(node_root, root_kids, 3);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 4);
    CHECK(test, target_index_of(node_btn_a) != jui_row_none && target_index_of(node_label) == jui_row_none);
    CHECK(test, target_index_of(node_tip) == jui_row_none && target_index_of(node_dialog) == jui_row_none);
    CHECK(test, target_index_of(node_extra) != jui_row_none);
    end_session();
}

static void build_closed_modal_scene(void) {
    const uint32_t root_kids[] = {node_tip, node_extra, node_dialog};
    const uint32_t pop_kids[] = {node_child, node_extra_t};
    const uint32_t dlg_kid = node_btn_b;
    add_node(node_root, 0, "root", "Column");
    add_button(node_btn_a, node_btn_a_t, "Pay", "pay");
    set_checks_path(node_btn_a, "/checks");
    set_path_bool("/checks/0/condition", 0);
    add_tip(node_tip, "tip", node_btn_a);
    add_icon(node_child, "info");
    add_node(node_extra, overlay_popover_kind, "pop", 0);
    add_node(node_extra_t, 0, "card", "Text");
    set_text(node_extra_t, 0, "text", "Body");
    set_children(node_extra, pop_kids, 2);
    set_bool(node_extra, 0, 0);
    add_node(node_dialog, overlay_dialog_kind, "dlg", 0);
    set_text(node_dialog, 0, 0, "Modal");
    set_bool(node_dialog, 1, 0);
    add_button(node_btn_b, node_btn_b_t, "OK", "ok");
    set_children(node_dialog, &dlg_kid, 1);
    set_children(node_root, root_kids, 3);
}

static void closed_button_modal_and_popover(ctest_t *test) {
    begin_session(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_TOUCH);
    build_closed_modal_scene();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    JuiRect btn = engine.frame.targets[target_index_of(node_btn_a)].rect;
    hold_at(sdk_left(btn.point) + 8, sdk_top(btn.point) + 8);
    CHECK(test, has_box(node_tip, sdk_box_card) && drain_actions() == 0);
    set_path_bool("/checks/0/condition", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    tap_at(sdk_left(btn.point) + 8, sdk_top(btn.point) + 8);
    CHECK_EQ_U64(test, drain_actions(), 1);
    set_bool(node_dialog, 1, 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_engine_target_at(&engine, btn.point) == jui_row_none);
    end_session();
}

static void menu_and_text_tooltips(ctest_t *test) {
    const uint32_t menu_kids[] = {node_child, node_btn_a};
    const uint32_t root_kids[] = {node_tip, node_extra};
    begin_session(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    add_node(node_root, 0, "root", "Column");
    add_icon(node_child, "info");
    add_node(node_btn_a, overlay_menu_item_kind, "item", 0);
    set_text(node_btn_a, 0, 0, "Copy");
    add_node(node_btn_b, overlay_menu_kind, "menu", 0);
    set_bool(node_btn_b, 0, 0);
    set_children(node_btn_b, menu_kids, 2);
    add_tip(node_tip, "tip_m", node_btn_b);
    add_node(node_label, 0, "txt", "Text");
    set_text(node_label, 0, "text", "Hint");
    add_tip(node_extra, "tip_t", node_label);
    set_children(node_root, root_kids, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    CHECK(test, target_index_of(node_btn_b) != jui_row_none && target_index_of(node_tip) == jui_row_none);
    CHECK(test, target_index_of(node_extra) != jui_row_none);
    JuiRect rect = engine.frame.targets[target_index_of(node_extra)].rect;
    send_pointer(records_pointer_move, 0, sdk_point(sdk_left(rect.point) + 4, sdk_top(rect.point) + 4), 1000000u);
    jui_engine_frame(&engine);
    CHECK(test, has_box(node_extra, sdk_box_card));
    end_session();
}

CTEST_SUITE("tooltip_icon",
            { "icon_hover_focus_escape", icon_hover_focus_escape },
            { "touch_expand_and_dismiss", touch_expand_and_dismiss },
            { "neighbor_buttons_keep_every_pixel", neighbor_buttons_keep_every_pixel },
            { "nested_button_row_and_wrappers", nested_button_row_and_wrappers },
            { "closed_button_modal_and_popover", closed_button_modal_and_popover },
            { "menu_and_text_tooltips", menu_and_text_tooltips })
