#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    overlay_slot = 1,
    overlay_dialog_kind = 0,
    overlay_tooltip_kind = 3,
    dialog_title_slot = 0,
    dialog_open_slot = 1,
    tooltip_text_slot = 0,
    tooltip_placement_slot = 1,
    place_below = 1,
    place_above = 2,
    place_start = 3,
    place_end = 4,
    phone_width = 390,
    narrow_width = 320,
    phone_height = 300,
    scale_normal = 100,
    scale_large = 200,
    buffer_bytes = 512,
    node_root = 0,
    node_head = 1,
    node_tip = 2,
    node_btn = 3,
    node_btn_text = 4,
    node_other = 5,
    node_other_text = 6,
    node_dialog = 7,
    node_fill_base = 8,
    fill_count = 10
};

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static const char tip_words[] = "Prints the bill for the whole table on the printer";
static const char wide_label[] = "Print the bill for the whole table on the main printer";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static uint32_t sequence;
static JuiHostTheme saved_theme;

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

static void open_surface(uint32_t width, uint32_t scale) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = 0;
    surface->surface_id = tail_text(&writer, "main");
    apply_record(&writer);
    open_record(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = phone_height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer);
    open_record(&writer);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->text_scale = scale;
    apply_record(&writer);
}

static void begin_session(uint32_t density, uint32_t width, uint32_t scale) {
    RecordsWriter writer;
    sequence = 0;
    saved_theme = jui_host_theme_state();
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale);
    jui_engine_init(&engine);
    open_record(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = overlay_slot;
    catalog->catalog_hash = overlay_package()->catalog_hash;
    catalog->catalog_id = tail_text(&writer, overlay_id);
    apply_record(&writer);
    (void)jui_engine_register(&engine, overlay_package());
    open_surface(width, scale);
}

static void end_session(void) {
    (void)jui_host_theme_restore(&saved_theme);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = 0;
    component->type_name = tail_text(&writer, type);
    component->component_id = tail_text(&writer, name);
    apply_record(&writer);
}

static void add_overlay(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = overlay_slot;
    component->type = type;
    component->component_id = tail_text(&writer, name);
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

static void set_number(uint32_t slot, uint32_t key, int32_t value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_number;
    prop->number = value;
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

static void set_basic_number(uint32_t slot, const char *key_name, int32_t value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = slot;
    prop->key = sdk_slot_weight;
    prop->key_name = tail_text(&writer, key_name);
    prop->value = records_value_number;
    prop->number = value;
    apply_record(&writer);
}

static void send_pointer(uint32_t phase, uint32_t pos_x, uint32_t pos_y, uint64_t time) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = phase;
    pointer->buttons = records_button_touch;
    pointer->pos_x = (int32_t)(pos_x * jui_pointer_unit);
    pointer->pos_y = (int32_t)(pos_y * jui_pointer_unit);
    pointer->time = time;
    apply_record(&writer);
}

static void send_mouse_move(uint32_t pos_x, uint32_t pos_y, uint64_t time) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = records_pointer_move;
    pointer->pos_x = (int32_t)(pos_x * jui_pointer_unit);
    pointer->pos_y = (int32_t)(pos_y * jui_pointer_unit);
    pointer->time = time;
    apply_record(&writer);
}

static void send_wheel(uint32_t pos_x, uint32_t pos_y, int32_t delta_y) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = records_pointer_scroll;
    pointer->pos_x = (int32_t)(pos_x * jui_pointer_unit);
    pointer->pos_y = (int32_t)(pos_y * jui_pointer_unit);
    pointer->delta_y = delta_y * (int32_t)jui_pointer_unit;
    pointer->time = (uint64_t)sequence * 1000000u;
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

static uint32_t frame_node_of(uint32_t component_slot) {
    uint32_t row = jui_component_row(&engine.tables, component_slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return jui_row_none;
}

static void send_frame(uint64_t time) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsFrame *frame = records_writer_start(&writer, records_kind_frame, 0);
    frame->time = time;
    apply_record(&writer);
}

static void hold_button(uint32_t btn_slot, uint64_t base_time) {
    uint32_t node = frame_node_of(btn_slot);
    uint32_t left = sdk_left(engine.frame.point[node]) + 10;
    uint32_t top = sdk_top(engine.frame.point[node]) + 10;
    send_pointer(records_pointer_down, left, top, base_time);
    send_pointer(records_pointer_move, left, top, base_time + 600000u);
    send_frame(base_time + 600000u);
    send_pointer(records_pointer_up, left, top, base_time + 616000u);
    jui_engine_frame(&engine);
}

static bool find_tip_rect(JuiRect *out) {
    uint32_t tip_node = frame_node_of(node_tip);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1u);
        if (draw->kind == jui_draw_rect && box == sdk_box_card && draw->node == tip_node) {
            out->point = draw->point;
            out->size = draw->size;
            return true;
        }
    }
    return false;
}

static bool rects_meet(JuiRect first, JuiRect second) {
    bool across = sdk_left(first.point) < sdk_left(second.point) + sdk_width(second.size) &&
                  sdk_left(second.point) < sdk_left(first.point) + sdk_width(first.size);
    bool down = sdk_top(first.point) < sdk_top(second.point) + sdk_height(second.size) &&
                sdk_top(second.point) < sdk_top(first.point) + sdk_height(first.size);
    return across && down;
}

static JuiRect slot_rect(uint32_t component_slot) {
    uint32_t node = frame_node_of(component_slot);
    JuiRect rect = {engine.frame.point[node], engine.frame.size[node]};
    return rect;
}

static void add_tip_and_button(uint32_t placement, const char *label) {
    const uint32_t tip_kids[] = {node_btn};
    const uint32_t btn_kids[] = {node_btn_text};
    add_overlay(node_tip, "tip", overlay_tooltip_kind);
    set_text(node_tip, tooltip_text_slot, 0, tip_words);
    set_number(node_tip, tooltip_placement_slot, (int32_t)placement);
    add_basic(node_btn, "btn", "Button");
    add_basic(node_btn_text, "btn_t", "Text");
    set_text(node_btn_text, 0, "text", label);
    set_children(node_btn, btn_kids, 1);
    set_children(node_tip, tip_kids, 1);
}

static void build_wide_page(uint32_t placement, uint32_t density, uint32_t width, uint32_t scale) {
    const uint32_t root_kids[] = {node_head, node_tip};
    begin_session(density, width, scale);
    add_basic(node_root, "root", "Column");
    add_basic(node_head, "head", "Text");
    set_text(node_head, 0, "text", "Head");
    add_tip_and_button(placement, wide_label);
    set_children(node_root, root_kids, 2);
    jui_engine_frame(&engine);
}

static void check_tip_safe(ctest_t *test, uint32_t win_width, uint32_t btn_slot) {
    JuiRect tip = {0, 0};
    JuiRect btn = slot_rect(btn_slot);
    CHECK(test, find_tip_rect(&tip));
    CHECK(test, sdk_left(tip.point) + sdk_width(tip.size) <= win_width);
    CHECK(test, sdk_top(tip.point) <= sdk_top(btn.point) + sdk_height(btn.size) + sdk_token(sdk_token_gap));
    CHECK(test, !rects_meet(tip, btn));
}

static void wide_button_all_placements_stay_inside(ctest_t *test) {
    const uint32_t placements[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_wide_page(placements[i], JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
        hold_button(node_btn, 2000000u);
        check_tip_safe(test, phone_width, node_btn);
        end_session();
    }
}

static void narrow_button_end_stays_at_right(ctest_t *test) {
    const uint32_t root_kids[] = {node_tip};
    begin_session(JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
    add_basic(node_root, "root", "Column");
    add_tip_and_button(place_end, "Pay");
    set_children(node_root, root_kids, 1);
    jui_engine_frame(&engine);
    hold_button(node_btn, 2000000u);
    JuiRect tip = {0, 0};
    JuiRect btn = slot_rect(node_btn);
    CHECK(test, find_tip_rect(&tip));
    CHECK(test, sdk_left(tip.point) >= sdk_left(btn.point) + sdk_width(btn.size));
    CHECK(test, sdk_left(tip.point) + sdk_width(tip.size) <= phone_width);
    end_session();
}

static void right_edge_button_below_moves_in(ctest_t *test) {
    const uint32_t root_kids[] = {node_head, node_tip};
    begin_session(JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
    add_basic(node_root, "root", "Row");
    add_basic(node_head, "space", "Text");
    set_text(node_head, 0, "text", "");
    set_basic_number(node_head, "weight", 1);
    add_tip_and_button(place_below, "Pay");
    set_children(node_root, root_kids, 2);
    jui_engine_frame(&engine);
    hold_button(node_btn, 2000000u);
    check_tip_safe(test, phone_width, node_btn);
    JuiRect tip = {0, 0};
    JuiRect btn = slot_rect(node_btn);
    CHECK(test, find_tip_rect(&tip));
    CHECK(test, sdk_top(tip.point) >= sdk_top(btn.point) + sdk_height(btn.size));
    CHECK_EQ_U64(test, sdk_left(tip.point) + sdk_width(tip.size), phone_width);
    end_session();
}

static void large_text_320_all_placements(ctest_t *test) {
    const uint32_t placements[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_wide_page(placements[i], JUI_THEME_DENSITY_TOUCH, narrow_width, scale_large);
        hold_button(node_btn, 2000000u);
        check_tip_safe(test, narrow_width, node_btn);
        end_session();
    }
}

static void mouse_and_keyboard_match_hold(ctest_t *test) {
    build_wide_page(place_end, JUI_THEME_DENSITY_COMFORTABLE, phone_width, scale_normal);
    JuiRect btn = slot_rect(node_btn);
    hold_button(node_btn, 2000000u);
    JuiRect held = {0, 0};
    CHECK(test, find_tip_rect(&held));
    send_key(records_key_named_base + records_named_escape);
    engine.focus.row = jui_row_none;
    jui_engine_frame(&engine);
    send_mouse_move(sdk_left(btn.point) + 10, sdk_top(btn.point) + 10, 4000000u);
    jui_engine_frame(&engine);
    JuiRect hovered = {0, 0};
    CHECK(test, find_tip_rect(&hovered));
    CHECK_EQ_U64(test, hovered.point, held.point);
    send_mouse_move(380, 290, 5000000u);
    engine.focus.keyboard = jui_focus_shown;
    engine.focus.row = jui_component_row(&engine.tables, node_btn);
    jui_engine_frame(&engine);
    JuiRect focused = {0, 0};
    CHECK(test, find_tip_rect(&focused));
    CHECK_EQ_U64(test, focused.point, held.point);
    end_session();
}

static void tooltip_in_dialog_stays_inside(ctest_t *test) {
    const uint32_t root_kids[] = {node_dialog};
    const uint32_t dlg_kids[] = {node_tip};
    const uint32_t placements[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        begin_session(JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
        add_basic(node_root, "root", "Column");
        add_overlay(node_dialog, "dlg", overlay_dialog_kind);
        set_text(node_dialog, dialog_title_slot, 0, "Bill");
        set_bool(node_dialog, dialog_open_slot, 1);
        add_tip_and_button(placements[i], wide_label);
        set_children(node_dialog, dlg_kids, 1);
        set_children(node_root, root_kids, 1);
        jui_engine_frame(&engine);
        hold_button(node_btn, 2000000u);
        check_tip_safe(test, phone_width, node_btn);
        end_session();
    }
}

static void scrolled_page_tip_stands_at_button(ctest_t *test) {
    uint32_t root_kids[fill_count + 1];
    begin_session(JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
    add_basic(node_root, "root", "Column");
    for (uint32_t i = 0; i < fill_count; i++) {
        add_basic(node_fill_base + i, "row", "Text");
        set_text(node_fill_base + i, 0, "text", "Filler line for scrolling");
        root_kids[i] = node_fill_base + i;
    }
    add_tip_and_button(place_end, wide_label);
    root_kids[fill_count] = node_tip;
    set_children(node_root, root_kids, fill_count + 1);
    jui_engine_frame(&engine);
    send_wheel(100, 100, 200);
    jui_engine_frame(&engine);
    uint32_t scrolled = jui_frame_scrolled(&engine, frame_node_of(node_root));
    CHECK(test, scrolled > 0);
    JuiRect btn = slot_rect(node_btn);
    uint32_t left = sdk_left(btn.point) + 10;
    uint32_t top = sdk_top(btn.point) - scrolled + 10;
    send_pointer(records_pointer_down, left, top, 2000000u);
    send_pointer(records_pointer_move, left, top, 2600000u);
    send_frame(2600000u);
    send_pointer(records_pointer_up, left, top, 2616000u);
    jui_engine_frame(&engine);
    check_tip_safe(test, phone_width, node_btn);
    end_session();
}

static void escape_and_outside_tap_dismiss_tip(ctest_t *test) {
    const uint32_t root_kids[] = {node_head, node_tip, node_other};
    const uint32_t other_kids[] = {node_other_text};
    begin_session(JUI_THEME_DENSITY_TOUCH, phone_width, scale_normal);
    add_basic(node_root, "root", "Column");
    add_basic(node_head, "head", "Text");
    set_text(node_head, 0, "text", "Head");
    add_tip_and_button(place_end, wide_label);
    add_basic(node_other, "other", "Button");
    add_basic(node_other_text, "other_t", "Text");
    set_text(node_other_text, 0, "text", "Other");
    set_children(node_other, other_kids, 1);
    set_children(node_root, root_kids, 3);
    jui_engine_frame(&engine);
    JuiRect tip = {0, 0};
    hold_button(node_btn, 2000000u);
    CHECK(test, find_tip_rect(&tip));
    send_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, !find_tip_rect(&tip));
    hold_button(node_btn, 4000000u);
    CHECK(test, find_tip_rect(&tip));
    JuiRect other = slot_rect(node_other);
    send_pointer(records_pointer_down, sdk_left(other.point) + 10, sdk_top(other.point) + 10, 5000000u);
    send_pointer(records_pointer_up, sdk_left(other.point) + 10, sdk_top(other.point) + 10, 5016000u);
    jui_engine_frame(&engine);
    CHECK(test, !find_tip_rect(&tip));
    end_session();
}

CTEST_SUITE("tooltip_inside",
            { "wide_button_all_placements_stay_inside", wide_button_all_placements_stay_inside },
            { "narrow_button_end_stays_at_right", narrow_button_end_stays_at_right },
            { "right_edge_button_below_moves_in", right_edge_button_below_moves_in },
            { "large_text_320_all_placements", large_text_320_all_placements },
            { "mouse_and_keyboard_match_hold", mouse_and_keyboard_match_hold },
            { "tooltip_in_dialog_stays_inside", tooltip_in_dialog_stays_inside },
            { "scrolled_page_tip_stands_at_button", scrolled_page_tip_stands_at_button },
            { "escape_and_outside_tap_dismiss_tip", escape_and_outside_tap_dismiss_tip })
