#include "ctest/ctest.h"
#include "packages/form/form.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/program.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    overlay_slot = 1,
    form_slot = 2,
    kind_dialog = 0,
    kind_popover = 2,
    kind_tooltip = 3,
    kind_select = 0,
    kind_select_option = 1,
    win_width = 480,
    win_height = 400,
    buffer_bytes = 1024,
    program_bytes = 128,
    node_root = 0,
    node_tip = 1,
    node_popover = 2,
    node_anchor = 3,
    node_body_btn = 4,
    node_body_txt = 5,
    node_dialog = 6,
    node_select = 7,
    node_opt_a = 8,
    node_opt_b = 9,
    node_extra_a = 10,
    node_extra_b = 11,
    node_extra_c = 12,
    node_extra_d = 13,
    node_extra_e = 14,
    node_extra_f = 15,
    node_extra_g = 16,
    node_extra_h = 17,
    node_extra_i = 18,
    node_extra_j = 19,
    node_extra_k = 20,
    button_total = 200
};

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static uint32_t sequence;
static JuiHostTheme saved_theme;
static RecordsProgramWriter prog_writer;

static JuiApplyStatus last_status;

static void apply_record(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    last_status = jui_engine_apply(&engine, bytes);
}

static RecordsSpan tail_text(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, (uint32_t)strlen(text));
}

static void open_record(RecordsWriter *writer) {
    sequence++;
    records_writer_open(writer, buffer, buffer_bytes, sequence);
}

static void register_catalog(uint32_t slot, uint32_t hash, const char *catalog_id) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = slot;
    catalog->catalog_hash = hash;
    catalog->catalog_id = tail_text(&writer, catalog_id);
    apply_record(&writer);
}

static void begin_session(void) {
    RecordsWriter writer;
    sequence = 0;
    saved_theme = jui_host_theme_state();
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100);
    jui_engine_init(&engine);
    register_catalog(overlay_slot, overlay_package()->catalog_hash, overlay_id);
    (void)jui_engine_register(&engine, overlay_package());
    register_catalog(form_slot, form_package()->catalog_hash, form_id);
    (void)jui_engine_register(&engine, form_package());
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

static RecordsSpan id_for_slot(RecordsWriter *writer, uint32_t slot) {
    static const char alpha[] = "abcdefghijklmnopqrstuvwxyz";
    char name[4];
    if (slot == node_root) {
        return tail_text(writer, "root");
    }
    name[0] = 'c';
    name[1] = alpha[slot % 26u];
    name[2] = alpha[(slot / 26u) % 26u];
    name[3] = alpha[(slot / 676u) % 26u];
    return records_writer_tail(writer, name, 4);
}

static void add_node(uint32_t slot, uint32_t catalog, uint32_t type, const char *type_name) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsComponent *comp = records_writer_start(&writer, records_kind_component, 0);
    comp->component = slot;
    comp->catalog = type_name == 0 ? catalog : 0;
    comp->type_name = type_name == 0 ? (RecordsSpan){0, 0} : tail_text(&writer, type_name);
    comp->type = type_name == 0 ? type : 0;
    comp->component_id = id_for_slot(&writer, slot);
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

static void set_empty_list(uint32_t slot, uint32_t key) {
    uint8_t code[program_bytes];
    RecordsWriter writer;
    records_program_reset(&prog_writer);
    records_program_emit(&prog_writer, records_op_list, 0, 0);
    uint32_t length = records_program_finish(&prog_writer, code, sizeof code);
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_program;
    prop->text = records_writer_tail(&writer, code, length);
    apply_record(&writer);
}

static void prog_text(uint32_t code, const char *text) {
    uint8_t bytes[program_bytes];
    uint32_t length = (uint32_t)strlen(text);
    memcpy(bytes, text, length);
    records_program_text(&prog_writer, code, bytes, length);
}

static void set_action(uint32_t slot, const char *name) {
    uint8_t code[program_bytes];
    records_program_reset(&prog_writer);
    prog_text(records_op_string, "name");
    prog_text(records_op_string, name);
    records_program_emit(&prog_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&prog_writer, code, sizeof code);
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = 1;
    prop->key_name = tail_text(&writer, "action");
    prop->value = records_value_program;
    prop->flags = records_property_event;
    prop->text = records_writer_tail(&writer, code, length);
    apply_record(&writer);
}

static void add_button(uint32_t slot, uint32_t text_slot, const char *label) {
    add_node(slot, 0, 0, "Button");
    add_node(text_slot, 0, 0, "Text");
    set_text(text_slot, 0, "text", label);
    set_children(slot, &text_slot, 1);
    set_action(slot, label);
}

static void add_tip(uint32_t slot, uint32_t child) {
    add_node(slot, overlay_slot, kind_tooltip, 0);
    set_text(slot, 0, 0, "Help tip");
    set_children(slot, &child, 1);
}

static void add_option(uint32_t slot, const char *label) {
    add_node(slot, form_slot, kind_select_option, 0);
    set_text(slot, 0, 0, label);
    set_text(slot, 1, 0, label);
}

static void send_tab(void) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + records_named_tab;
    key->time = (uint64_t)sequence * 1000000u;
    apply_record(&writer);
    jui_engine_frame(&engine);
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

static uint32_t target_index_of(uint32_t slot) {
    uint32_t node = frame_node_of(slot);
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        if (engine.frame.targets[i].node == node) {
            return i;
        }
    }
    return jui_row_none;
}

static SdkPoint target_center(uint32_t slot) {
    JuiRect rect = engine.frame.targets[target_index_of(slot)].rect;
    return sdk_point(sdk_left(rect.point) + sdk_width(rect.size) / 2, sdk_top(rect.point) + sdk_height(rect.size) / 2);
}

static uint32_t focused_node(void) {
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        const JuiTarget *target = &engine.frame.targets[i];
        if (target->row == engine.focus.row && target->item == engine.focus.item) {
            return target->node;
        }
    }
    return jui_row_none;
}

static void check_hit(ctest_t *test, uint32_t slot) {
    uint32_t index = target_index_of(slot);
    CHECK(test, index != jui_row_none);
    if (index != jui_row_none) {
        CHECK_EQ_U64(test, jui_engine_target_at(&engine, target_center(slot)), index);
    }
}

static void tooltip_popover_open(ctest_t *test) {
    const uint32_t pop_kids[] = {node_anchor, node_body_btn};
    const uint32_t root_kid = node_tip;
    begin_session();
    add_node(node_root, 0, 0, "Column");
    add_node(node_anchor, 0, 0, "Icon");
    set_text(node_anchor, 0, "name", "info");
    add_button(node_body_btn, node_body_txt, "Action");
    add_node(node_popover, overlay_slot, kind_popover, 0);
    set_bool(node_popover, 0, 1);
    set_children(node_popover, pop_kids, 2);
    add_tip(node_tip, node_popover);
    set_children(node_root, &root_kid, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    CHECK(test, target_index_of(node_tip) == jui_row_none);
    check_hit(test, node_popover);
    check_hit(test, node_body_btn);
    CHECK(test, engine.frame.overlay_count == 1 && target_index_of(node_body_btn) >= engine.frame.overlays[0].first_target);
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_body_btn));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_popover));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_body_btn));
    end_session();
}

static void build_select_dialog(void) {
    const uint32_t opt_kids[] = {node_opt_a, node_opt_b};
    const uint32_t dlg_kid = node_tip;
    const uint32_t root_kid = node_dialog;
    add_node(node_root, 0, 0, "Column");
    add_option(node_opt_a, "Tea");
    add_option(node_opt_b, "Coffee");
    add_node(node_select, form_slot, kind_select, 0);
    set_text(node_select, 0, 0, "Drink");
    set_empty_list(node_select, 1);
    set_bool(node_select, 4, 1);
    set_children(node_select, opt_kids, 2);
    add_tip(node_tip, node_select);
    add_node(node_dialog, overlay_slot, kind_dialog, 0);
    set_text(node_dialog, 0, 0, "Order");
    set_bool(node_dialog, 1, 1);
    set_children(node_dialog, &dlg_kid, 1);
    set_children(node_root, &root_kid, 1);
}

static void tooltip_select_in_dialog(ctest_t *test) {
    begin_session();
    build_select_dialog();
    jui_engine_frame(&engine);
    CHECK(test, target_index_of(node_tip) == jui_row_none);
    check_hit(test, node_select);
    check_hit(test, node_opt_a);
    check_hit(test, node_opt_b);
    CHECK(test, engine.frame.modal_first <= engine.frame.target_count);
    CHECK(test, target_index_of(node_opt_a) >= engine.frame.overlays[1].first_target);
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_select));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_opt_a));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_select));
    RecordsWriter writer;
    open_record(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + records_named_tab;
    key->modifiers = records_modifier_shift;
    key->time = (uint64_t)sequence * 1000000u;
    apply_record(&writer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_opt_b));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_select));
    end_session();
}

static void tooltip_wrapping_dialog_keeps_floors(ctest_t *test) {
    const uint32_t root_kid = node_tip;
    const uint32_t dlg_kid = node_body_btn;
    begin_session();
    add_node(node_root, 0, 0, "Column");
    add_button(node_body_btn, node_body_txt, "OK");
    add_node(node_dialog, overlay_slot, kind_dialog, 0);
    set_text(node_dialog, 0, 0, "Confirm");
    set_bool(node_dialog, 1, 1);
    set_children(node_dialog, &dlg_kid, 1);
    add_tip(node_tip, node_dialog);
    set_children(node_root, &root_kid, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, last_status, jui_apply_ok);
    CHECK_EQ_U64(test, engine.frame.nodes, 5);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    CHECK_EQ_U64(test, engine.frame.modal_first, 1);
    CHECK_EQ_U64(test, engine.frame.target_floor, 1);
    CHECK_EQ_U64(test, engine.frame.overlays[0].first_target, 1);
    check_hit(test, node_body_btn);
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_body_btn));
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(node_body_btn));
    end_session();
}

static void tooltip_siblings_bfs_order(ctest_t *test) {
    const uint32_t root_kids[] = {node_tip, node_extra_c, node_extra_f, node_extra_g, node_extra_k};
    const uint32_t pair_kids[] = {node_extra_h, node_extra_i};
    begin_session();
    add_node(node_root, 0, 0, "Column");
    add_button(node_body_btn, node_body_txt, "One");
    add_tip(node_tip, node_body_btn);
    add_button(node_extra_a, node_extra_b, "Two");
    add_tip(node_extra_c, node_extra_a);
    add_node(node_extra_d, 0, 0, "Icon");
    set_text(node_extra_d, 0, "name", "info");
    add_tip(node_extra_f, node_extra_d);
    add_button(node_extra_g, node_extra_e, "Other");
    add_button(node_extra_h, node_anchor, "Left");
    add_button(node_extra_i, node_popover, "Right");
    add_node(node_extra_j, 0, 0, "Row");
    set_children(node_extra_j, pair_kids, 2);
    add_tip(node_extra_k, node_extra_j);
    set_children(node_root, root_kids, 5);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 6);
    CHECK(test, target_index_of(node_tip) == jui_row_none && target_index_of(node_extra_c) == jui_row_none);
    CHECK(test, target_index_of(node_extra_k) == jui_row_none && target_index_of(node_extra_f) != jui_row_none);
    CHECK(test, engine.frame.tooltip_seen);
    end_session();
}

static uint32_t many_kids[button_total];

static void two_hundred_buttons_no_tooltip(ctest_t *test) {
    begin_session();
    add_node(node_root, 0, 0, "Column");
    for (uint32_t i = 0; i < button_total; i++) {
        uint32_t btn_slot = 10u + i * 2u;
        uint32_t txt_slot = btn_slot + 1u;
        add_button(btn_slot, txt_slot, "Go");
        many_kids[i] = btn_slot;
    }
    set_children(node_root, many_kids, button_total);
    engine.frame.tooltip_seen = true;
    engine.frame.target_floor = 99;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, last_status, jui_apply_ok);
    CHECK_EQ_U64(test, engine.frame.nodes, 1 + button_total * 2);
    CHECK_EQ_U64(test, engine.frame.target_count, button_total);
    CHECK_EQ_U64(test, engine.frame.target_floor, 0);
    CHECK(test, !engine.frame.tooltip_seen);
    send_tab();
    CHECK_EQ_U64(test, focused_node(), frame_node_of(many_kids[0]));
    end_session();
}

CTEST_SUITE("tooltip_overlay",
            { "tooltip_popover_open", tooltip_popover_open },
            { "tooltip_select_in_dialog", tooltip_select_in_dialog },
            { "tooltip_wrapping_dialog_keeps_floors", tooltip_wrapping_dialog_keeps_floors },
            { "tooltip_siblings_bfs_order", tooltip_siblings_bfs_order },
            { "two_hundred_buttons_no_tooltip", two_hundred_buttons_no_tooltip })
