#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    overlay_slot = 1,
    tooltip_kind = 3,
    dialog_kind = 0,
    tooltip_text_slot = 0,
    tooltip_placement_slot = 1,
    dialog_title_slot = 0,
    dialog_open_slot = 1,
    place_below = 1,
    place_above = 2,
    place_start = 3,
    place_end = 4,
    buffer_bytes = 512,
    window_w = 390,
    window_h = 300,
    narrow_w = 320,
    scale_normal = 100,
    scale_double = 200
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} Box;

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static const char tip_words[] = "Prints the bill for the whole table on the printer";
static const char long_button[] = "Print the full bill for the whole table now";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint32_t sequence;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void open_rec(RecordsWriter *writer) {
    sequence++;
    records_writer_open(writer, buffer, buffer_bytes, sequence);
}

static RecordsSpan tail_text(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, (uint32_t)strlen(text));
}

static void start_page(uint32_t width, uint32_t height, uint32_t text_scale) {
    RecordsWriter writer;
    sequence = 0;
    jui_engine_init(&engine);
    open_rec(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = overlay_slot;
    catalog->catalog_hash = overlay_package()->catalog_hash;
    catalog->catalog_id = tail_text(&writer, overlay_id);
    apply(&writer);
    (void)jui_engine_register(&engine, overlay_package());
    open_rec(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = 0;
    surface->surface_id = tail_text(&writer, "main");
    apply(&writer);
    open_rec(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply(&writer);
    open_rec(&writer);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->scheme = records_scheme_light;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = text_scale;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsComponent *comp = records_writer_start(&writer, records_kind_component, 0);
    comp->component = slot;
    comp->catalog = 0;
    comp->type_name = tail_text(&writer, type);
    comp->component_id = tail_text(&writer, name);
    apply(&writer);
}

static void add_overlay(uint32_t slot, uint32_t kind, const char *name) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsComponent *comp = records_writer_start(&writer, records_kind_component, 0);
    comp->component = slot;
    comp->catalog = overlay_slot;
    comp->type = kind;
    comp->component_id = tail_text(&writer, name);
    apply(&writer);
}

static void set_str(uint32_t comp, uint32_t key, const char *text) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = comp;
    prop->key = key;
    prop->value = records_value_string;
    prop->text = tail_text(&writer, text);
    apply(&writer);
}

static void set_num(uint32_t comp, uint32_t key, int32_t value) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = comp;
    prop->key = key;
    prop->value = records_value_number;
    prop->number = value;
    apply(&writer);
}

static void set_named(uint32_t comp, const char *key, const char *value) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = comp;
    prop->key_name = tail_text(&writer, key);
    prop->value = records_value_string;
    prop->text = tail_text(&writer, value);
    apply(&writer);
}

static void set_flag(uint32_t comp, uint32_t key, bool value) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsProperty *prop = records_writer_start(&writer, records_kind_property, 0);
    prop->component = comp;
    prop->key = key;
    prop->value = records_value_boolean;
    prop->number = value ? 1 : 0;
    apply(&writer);
}

static void set_kids(uint32_t comp, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = comp;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof(uint32_t));
    apply(&writer);
}

static void add_text(uint32_t slot, const char *name, const char *text) {
    add_basic(slot, name, "Text");
    set_named(slot, "text", text);
}

static void add_tip_button(int32_t placement, const char *words, const char *label) {
    add_overlay(2, tooltip_kind, "tip");
    set_str(2, tooltip_text_slot, words);
    if (placement > 0) {
        set_num(2, tooltip_placement_slot, placement);
    }
    add_basic(3, "btn", "Button");
    add_text(4, "btn_t", label);
    const uint32_t btn_kids[] = {4};
    set_kids(3, btn_kids, 1);
    const uint32_t tip_kids[] = {3};
    set_kids(2, tip_kids, 1);
}

static void build_page(uint32_t width, uint32_t scale, int32_t placement, const char *label) {
    start_page(width, window_h, scale);
    add_basic(0, "root", "Column");
    add_text(1, "head", "Head");
    add_tip_button(placement, tip_words, label);
    const uint32_t root_kids[] = {1, 2};
    set_kids(0, root_kids, 2);
}

static uint32_t node_for(uint32_t component) {
    uint32_t row = jui_component_row(&engine.tables, component);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return jui_row_none;
}

static Box find_tip_box(ctest_t *test, uint32_t tip_node) {
    Box found = {0, 0, 0, 0};
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1);
        if (draw->kind == jui_draw_rect && draw->node == tip_node && box == sdk_box_card) {
            found = (Box){sdk_left(draw->point), sdk_top(draw->point), sdk_width(draw->size), sdk_height(draw->size)};
            count++;
        }
    }
    CHECK_EQ_U64(test, count, 1);
    return found;
}

static Box node_box(uint32_t node) {
    return (Box){sdk_left(engine.frame.point[node]), sdk_top(engine.frame.point[node]),
                 sdk_width(engine.frame.size[node]), sdk_height(engine.frame.size[node])};
}

static bool boxes_meet(Box first, Box second) {
    bool across = first.left < second.left + second.width && second.left < first.left + first.width;
    bool down = first.top < second.top + second.height && second.top < first.top + first.height;
    return across && down;
}

static void show_by_focus(uint32_t btn_node) {
    jui_engine_frame(&engine);
    engine.focus.keyboard = jui_focus_shown;
    engine.focus.row = engine.frame.row[btn_node];
    jui_engine_frame(&engine);
}

static void check_tip_inside(ctest_t *test, uint32_t tip_node, uint32_t btn_node, uint32_t width) {
    Box tip = find_tip_box(test, tip_node);
    Box btn = node_box(btn_node);
    CHECK(test, tip.left + tip.width <= width);
    CHECK(test, tip.top + tip.height <= window_h);
    CHECK(test, !boxes_meet(tip, btn));
}

static void wide_button_all_placements_stay_inside(ctest_t *test) {
    const int32_t places[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_page(window_w, scale_normal, places[i], long_button);
        jui_engine_frame(&engine);
        uint32_t tip = node_for(2);
        uint32_t btn = node_for(3);
        show_by_focus(btn);
        check_tip_inside(test, tip, btn, window_w);
    }
}

static void narrow_button_end_stays_at_right(ctest_t *test) {
    start_page(window_w, window_h, scale_normal);
    add_basic(0, "root", "Row");
    add_tip_button(place_end, tip_words, "Pay");
    const uint32_t root_kids[] = {2};
    set_kids(0, root_kids, 1);
    jui_engine_frame(&engine);
    uint32_t tip_node = node_for(2);
    uint32_t btn_node = node_for(3);
    show_by_focus(btn_node);
    Box tip = find_tip_box(test, tip_node);
    Box btn = node_box(btn_node);
    CHECK(test, tip.left >= btn.left + btn.width);
    CHECK(test, tip.left + tip.width <= window_w);
}

static void right_edge_button_below_moves_in(ctest_t *test) {
    start_page(window_w, window_h, scale_normal);
    add_basic(0, "root", "Row");
    set_named(0, "justify", "end");
    add_tip_button(place_below, tip_words, "Pay");
    const uint32_t root_kids[] = {2};
    set_kids(0, root_kids, 1);
    jui_engine_frame(&engine);
    show_by_focus(node_for(3));
    Box tip = find_tip_box(test, node_for(2));
    Box btn = node_box(node_for(3));
    CHECK(test, btn.left + tip.width > window_w);
    CHECK(test, tip.left + tip.width <= window_w);
    CHECK(test, !boxes_meet(tip, btn));
}

static void double_text_at_narrow_width_stays_inside(ctest_t *test) {
    const int32_t places[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_page(narrow_w, scale_double, places[i], long_button);
        jui_engine_frame(&engine);
        uint32_t tip = node_for(2);
        uint32_t btn = node_for(3);
        show_by_focus(btn);
        check_tip_inside(test, tip, btn, narrow_w);
    }
}

static void hover_at(uint32_t pos_x, uint32_t pos_y) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->time = 1000000;
    pointer->phase = records_pointer_move;
    pointer->pos_x = (int32_t)pos_x * jui_pointer_unit;
    pointer->pos_y = (int32_t)pos_y * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void mouse_and_focus_match(ctest_t *test) {
    const int32_t places[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_page(window_w, scale_normal, places[i], long_button);
        jui_engine_frame(&engine);
        uint32_t tip_node = node_for(2);
        uint32_t btn_node = node_for(3);
        Box btn = node_box(btn_node);
        show_by_focus(btn_node);
        Box by_focus = find_tip_box(test, tip_node);
        engine.focus.row = jui_row_none;
        hover_at(btn.left + btn.width / 2, btn.top + btn.height / 2);
        Box by_mouse = find_tip_box(test, tip_node);
        CHECK_EQ_U64(test, by_mouse.left, by_focus.left);
        CHECK_EQ_U64(test, by_mouse.top, by_focus.top);
    }
}

static void build_dialog_page(int32_t placement) {
    start_page(window_w, window_h, scale_normal);
    add_basic(0, "root", "Column");
    add_overlay(1, dialog_kind, "dlg");
    set_str(1, dialog_title_slot, "Bill");
    set_flag(1, dialog_open_slot, true);
    add_tip_button(placement, tip_words, long_button);
    const uint32_t dlg_kids[] = {2};
    set_kids(1, dlg_kids, 1);
    const uint32_t root_kids[] = {1};
    set_kids(0, root_kids, 1);
}

static void tooltip_in_dialog_stays_inside(ctest_t *test) {
    const int32_t places[] = {place_below, place_above, place_start, place_end};
    for (uint32_t i = 0; i < 4; i++) {
        build_dialog_page(places[i]);
        jui_engine_frame(&engine);
        uint32_t tip = node_for(2);
        uint32_t btn = node_for(3);
        show_by_focus(btn);
        check_tip_inside(test, tip, btn, window_w);
    }
}

static void build_room_page(int32_t placement) {
    start_page(window_w, window_h, scale_normal);
    add_basic(0, "root", "Column");
    add_basic(1, "row", "Row");
    set_named(1, "justify", "end");
    add_text(6, "top", "Top line one two three four five six seven eight nine ten eleven twelve");
    add_text(7, "top2", "Second line one two three four five six seven eight nine ten eleven twelve");
    add_tip_button(placement, "Short", "Pay");
    const uint32_t row_kids[] = {2};
    set_kids(1, row_kids, 1);
    const uint32_t root_kids[] = {6, 7, 1};
    set_kids(0, root_kids, 3);
}

static void above_and_start_keep_their_side_with_room(ctest_t *test) {
    build_room_page(place_above);
    jui_engine_frame(&engine);
    show_by_focus(node_for(3));
    Box tip = find_tip_box(test, node_for(2));
    Box btn = node_box(node_for(3));
    CHECK(test, tip.top + tip.height <= btn.top);
    set_num(2, tooltip_placement_slot, place_start);
    jui_engine_frame(&engine);
    tip = find_tip_box(test, node_for(2));
    btn = node_box(node_for(3));
    CHECK_EQ_U64(test, tip.left + tip.width + sdk_token(sdk_token_gap), btn.left);
}

static void zero_room_below_still_draws_inside(ctest_t *test) {
    build_page(window_w, scale_normal, 0, long_button);
    jui_engine_frame(&engine);
    show_by_focus(node_for(3));
    check_tip_inside(test, node_for(2), node_for(3), window_w);
}

static void scroll_at(uint32_t pos_x, uint32_t pos_y, int32_t delta_y) {
    RecordsWriter writer;
    open_rec(&writer);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->time = 2000000;
    pointer->phase = records_pointer_scroll;
    pointer->pos_x = (int32_t)pos_x * jui_pointer_unit;
    pointer->pos_y = (int32_t)pos_y * jui_pointer_unit;
    pointer->delta_y = delta_y * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void build_scrolled_page(void) {
    start_page(window_w, 120, scale_normal);
    add_basic(0, "root", "List");
    add_text(1, "t1", "Top header line");
    add_tip_button(place_above, tip_words, "Pay");
    add_text(5, "t2", "Mid one two three four five six seven eight nine ten eleven twelve");
    add_text(6, "t3", "Three one two three four five six seven eight nine ten eleven twelve");
    add_text(7, "t4", "Four one two three four five six seven eight nine ten eleven twelve");
    add_text(8, "t5", "Five one two three four five six seven eight nine ten eleven twelve");
    const uint32_t root_kids[] = {1, 2, 5, 6, 7, 8};
    set_kids(0, root_kids, 6);
}

static Box find_draw_box(ctest_t *test, uint32_t node, uint32_t kind) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == kind && draw->node == node) {
            return (Box){sdk_left(draw->point), sdk_top(draw->point), sdk_width(draw->size), sdk_height(draw->size)};
        }
    }
    CHECK(test, false);
    return (Box){0, 0, 0, 0};
}

static void scrolled_page_tip_stands_at_button(ctest_t *test) {
    build_scrolled_page();
    jui_engine_frame(&engine);
    Box before = find_draw_box(test, node_for(3), jui_draw_rect);
    scroll_at(50, 50, 40);
    Box after = find_draw_box(test, node_for(3), jui_draw_rect);
    CHECK(test, after.top < before.top);
    show_by_focus(node_for(3));
    Box tip = find_tip_box(test, node_for(2));
    Box btn = find_draw_box(test, node_for(3), jui_draw_rect);
    uint32_t gap = sdk_token(sdk_token_gap);
    CHECK(test, tip.left + tip.width <= window_w);
    CHECK(test, tip.top == btn.top + btn.height + gap || tip.top + tip.height + gap == btn.top);
}

CTEST_SUITE("tooltip_inside",
            { "wide_button_all_placements_stay_inside", wide_button_all_placements_stay_inside },
            { "narrow_button_end_stays_at_right", narrow_button_end_stays_at_right },
            { "right_edge_button_below_moves_in", right_edge_button_below_moves_in },
            { "double_text_at_narrow_width_stays_inside", double_text_at_narrow_width_stays_inside },
            { "mouse_and_focus_match", mouse_and_focus_match },
            { "tooltip_in_dialog_stays_inside", tooltip_in_dialog_stays_inside },
            { "above_and_start_keep_their_side_with_room", above_and_start_keep_their_side_with_room },
            { "scrolled_page_tip_stands_at_button", scrolled_page_tip_stands_at_button },
            { "zero_room_below_still_draws_inside", zero_room_below_still_draws_inside })
