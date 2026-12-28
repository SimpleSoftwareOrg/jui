#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme_axes.h"
#include "tools/looks/contrast.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    root_node = 0,
    first_node = 1,
    second_node = 2,
    third_node = 3,
    node_count = 4,
    side = 40,
    view_side = 100,
    far_down = 300,
    focus_row = 7,
    icon_side = 20,
    button_side = 32,
    phone_side = 44,
    raster_side = 100,
    raster_bytes = 4,
    ink_row = 60,
    ink_columns = 4,
    channel_top = 255,
    overlap_shift = 16,
    icon_floor = 12,
    large_text = 200
};

static const double top_level = 255.0;
static const double near_step = 20.0;

static uint8_t pixels[raster_side * raster_side * raster_bytes];

static JuiEngine engine;
static Invariants checks;

static void fresh(uint32_t options) {
    jui_engine_init(&engine);
    invariants_start(&checks, options);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    engine.viewport = sdk_size(view_side, view_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == root_node ? jui_row_none : root_node;
        frame->point[node] = sdk_point(0, node * side);
        frame->size[node] = sdk_size(side, side);
    }
    frame->editor_node = jui_row_none;
}

static void entry(uint32_t node, uint32_t role, uint32_t flags) {
    JuiA11y *added = &engine.frame.a11y[engine.frame.a11y_count++];
    memset(added, 0, sizeof *added);
    added->node = node;
    added->role = role;
    added->flags = flags;
    added->text_length = 1;
}

static void rect(uint32_t node, uint32_t style) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = jui_draw_rect;
    draw->node = node;
    draw->point = engine.frame.point[node];
    draw->size = engine.frame.size[node];
    draw->style = style;
}

static void text(uint32_t node, uint32_t style) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = jui_draw_text;
    draw->node = node;
    draw->point = engine.frame.point[node];
    draw->size = engine.frame.size[node];
    draw->style = style;
    draw->text_length = 1;
}

static uint8_t level_of(double channel) {
    return (uint8_t)(channel < 0.0 ? 0.0 : (channel > top_level ? top_level : channel + 0.5));
}

static void put(uint32_t index, LooksShade shade) {
    pixels[index * raster_bytes] = level_of(shade.red);
    pixels[index * raster_bytes + 1] = level_of(shade.green);
    pixels[index * raster_bytes + 2] = level_of(shade.blue);
    pixels[index * raster_bytes + 3] = channel_top;
}

static void paint_ground(LooksShade ground) {
    LooksShade ink = looks_over(looks_ink(sdk_style_body), ground);
    for (uint32_t index = 0; index < raster_side * raster_side; index++) {
        put(index, ground);
    }
    for (uint32_t column = 0; column < ink_columns; column++) {
        put(ink_row * raster_side + column, ink);
    }
}

static uint32_t contrast_findings(void) {
    InvariantRaster raster = {pixels, raster_side, raster_side, raster_bytes, jui_scale_unit, 0, raster_side};
    invariants_frame(&checks, &engine);
    return invariants_contrast_plan(&checks, &engine) == 0 ? checks.found_count : invariants_contrast(&checks, &engine, &raster);
}

static bool broke(const char *rule) {
    uint32_t found = invariants_frame(&checks, &engine);
    return found > 0 && strcmp(checks.found[0].rule, rule) == 0;
}

static void two_radios_checked_in_one_group(ctest_t *test) {
    fresh(0);
    entry(first_node, sdk_role_radio, sdk_a11y_checked);
    entry(second_node, sdk_role_radio, sdk_a11y_checked);
    CHECK(test, broke("single_select"));
    fresh(0);
    entry(first_node, sdk_role_radio, sdk_a11y_checked);
    entry(second_node, sdk_role_radio, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void two_tabs_selected_in_one_tablist(ctest_t *test) {
    fresh(0);
    engine.frame.parent[third_node] = first_node;
    engine.frame.parent[second_node] = first_node;
    entry(first_node, sdk_role_tablist, 0);
    entry(second_node, sdk_role_tab, sdk_a11y_selected);
    entry(third_node, sdk_role_tab, sdk_a11y_selected);
    CHECK(test, broke("single_select"));
}

static void selected_item_without_its_box(ctest_t *test) {
    fresh(0);
    entry(first_node, sdk_role_listitem, sdk_a11y_has_selected | sdk_a11y_selected);
    CHECK(test, broke("paint_semantics"));
    CHECK_EQ_U64(test, checks.found[0].detail, 1);
    fresh(0);
    entry(first_node, sdk_role_listitem, sdk_a11y_has_selected | sdk_a11y_selected);
    rect(first_node, sdk_box_selection);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh(0);
    entry(first_node, sdk_role_listitem, sdk_a11y_has_selected);
    rect(first_node, sdk_box_selection);
    CHECK(test, broke("paint_semantics"));
}

static void open_folder(uint32_t box_height) {
    fresh(0);
    engine.frame.parent[second_node] = first_node;
    engine.frame.size[first_node] = sdk_size(side, side * 2);
    entry(first_node, sdk_role_listitem, sdk_a11y_has_selected | sdk_a11y_selected);
    entry(second_node, sdk_role_listitem, sdk_a11y_has_selected);
    rect(first_node, sdk_box_selection);
    engine.frame.draws[0].size = sdk_size(side, box_height);
}

static void open_folder_selection_covers_its_own_row(ctest_t *test) {
    open_folder(side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    open_folder(side / 2);
    CHECK(test, broke("paint_semantics"));
}

static void pressed_and_hover_are_exclusive(ctest_t *test) {
    fresh(0);
    engine.frame.row[first_node] = focus_row;
    engine.frame.row[second_node] = focus_row;
    engine.frame.item[second_node] = 1;
    rect(first_node, sdk_box_button | sdk_variant_pressed << sdk_variant_shift);
    rect(second_node, sdk_box_button | sdk_variant_pressed << sdk_variant_shift);
    CHECK(test, broke("pressed_exclusive"));
    fresh(0);
    rect(first_node, sdk_box_button | sdk_variant_hover << sdk_variant_shift);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh(invariant_touch);
    rect(first_node, sdk_box_button | sdk_variant_hover << sdk_variant_shift);
    CHECK(test, broke("hover_exclusive"));
}

static bool hover_found_after(uint32_t first_phase, uint32_t first_buttons, uint32_t phase, uint32_t buttons) {
    fresh(invariant_touch);
    const uint32_t records[2][2] = {{first_phase, first_buttons}, {phase, buttons}};
    for (uint32_t i = 0; i < 2; i++) {
        RecordsPointer pointer;
        memset(&pointer, 0, sizeof pointer);
        pointer.header.length = sizeof pointer;
        pointer.header.kind = records_kind_pointer;
        pointer.phase = records[i][0];
        pointer.buttons = records[i][1];
        invariants_note(&checks, (JuiBytes){(const uint8_t *)&pointer, sizeof pointer});
    }
    rect(first_node, sdk_box_button | sdk_variant_hover << sdk_variant_shift);
    return broke("hover_exclusive");
}

static void a_mouse_in_a_touch_run_may_hover(ctest_t *test) {
    CHECK(test, !hover_found_after(records_pointer_down, records_button_touch, records_pointer_move, 0));
    CHECK(test, !hover_found_after(records_pointer_up, records_button_touch, records_pointer_down, 0));
    CHECK(test, !hover_found_after(records_pointer_up, records_button_touch, records_pointer_move, 0));
    CHECK(test, hover_found_after(records_pointer_move, 0, records_pointer_down, records_button_touch));
    CHECK(test, hover_found_after(records_pointer_move, 0, records_pointer_up, records_button_touch));
    CHECK(test, hover_found_after(records_pointer_move, 0, records_pointer_cancel, 0));
}

static void tab_key(void) {
    RecordsKey key;
    memset(&key, 0, sizeof key);
    key.header.length = sizeof key;
    key.header.kind = records_kind_key;
    key.phase = records_key_down;
    key.code = records_key_named_base + records_named_tab;
    JuiBytes bytes = {(const uint8_t *)&key, sizeof key};
    invariants_note(&checks, bytes);
}

static void focus_moved_off_the_viewport(ctest_t *test) {
    fresh(0);
    engine.frame.row[second_node] = focus_row;
    engine.frame.point[second_node] = sdk_point(0, far_down);
    engine.frame.targets[engine.frame.target_count++].node = second_node;
    entry(second_node, sdk_role_button, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.focus.row = focus_row;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.focus.row = jui_row_none;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    tab_key();
    engine.focus.row = focus_row;
    CHECK(test, broke("focus_visible_after_move"));
}

static void focus_without_its_node(ctest_t *test) {
    fresh(0);
    engine.frame.row[second_node] = focus_row;
    engine.frame.targets[engine.frame.target_count++].node = second_node;
    entry(second_node, sdk_role_button, 0);
    engine.focus.row = focus_row;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.a11y[0].flags = sdk_a11y_hidden;
    CHECK(test, broke("focus_in_tree"));
    fresh(0);
    engine.focus.row = focus_row;
    CHECK(test, broke("focus_in_tree"));
}

static void a_focus_from_the_keyboard_is_drawn(ctest_t *test) {
    fresh(0);
    engine.frame.row[second_node] = focus_row;
    engine.frame.targets[engine.frame.target_count++].node = second_node;
    entry(second_node, sdk_role_button, 0);
    engine.focus.row = focus_row;
    engine.focus.keyboard = jui_focus_shown;
    rect(second_node, sdk_box_button | sdk_variant_hover << sdk_variant_shift);
    CHECK(test, broke("focus_shown"));
    engine.frame.point[second_node] = sdk_point(0, far_down);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.point[second_node] = sdk_point(0, side);
    engine.frame.draws[0].style = sdk_box_button | sdk_variant_focused << sdk_variant_shift;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.draws[0].style = sdk_box_focus_ring;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.draws[0].style = sdk_box_button;
    engine.focus.keyboard = jui_focus_pointed;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void focused_scope(uint32_t role, uint32_t flags) {
    fresh(0);
    engine.focus.row = focus_row;
    engine.focus.keyboard = jui_focus_opened;
    engine.frame.row[second_node] = focus_row;
    entry(second_node, role, flags);
    engine.frame.scope_marks[0].node = second_node;
    engine.frame.scope_mark_count = 1;
}

static void a_dialog_has_the_focus_itself(ctest_t *test) {
    focused_scope(sdk_role_dialog, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    focused_scope(sdk_role_dialog, sdk_a11y_hidden);
    CHECK(test, broke("focus_in_tree"));
    focused_scope(sdk_role_dialog, 0);
    engine.focus.keyboard = jui_focus_pointed;
    CHECK(test, broke("focus_in_tree"));
    focused_scope(sdk_role_text, 0);
    engine.frame.scope_marks[0].node = first_node;
    CHECK(test, broke("focus_in_tree"));
    engine.frame.scope_mark_count = 0;
    engine.focus.keyboard = jui_focus_pointed;
}

static bool opens_red(uint32_t role, uint32_t flags) {
    fresh(0);
    entry(first_node, role, sdk_a11y_invalid | flags);
    return broke("opens_red");
}

static void a_page_opens_without_red(ctest_t *test) {
    CHECK(test, opens_red(sdk_role_textbox, 0));
    CHECK(test, opens_red(sdk_role_checkbox, 0));
    CHECK(test, !opens_red(sdk_role_checkbox, sdk_a11y_checked));
    fresh(0);
    entry(first_node, sdk_role_textbox, sdk_a11y_invalid);
    engine.frame.a11y[0].value_length = 1;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.a11y[0].value_length = 0;
    checks.timeline.touched = true;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_list_without_rows_has_the_focus_itself(ctest_t *test) {
    focused_scope(sdk_role_group, 0);
    engine.frame.scope_mark_count = 0;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.focus.keyboard = jui_focus_shown;
    CHECK(test, broke("focus_in_tree"));
    engine.focus.keyboard = jui_focus_pointed;
}

static void unnamed_controls(ctest_t *test) {
    fresh(0);
    entry(first_node, sdk_role_button, 0);
    engine.frame.a11y[0].text_length = 0;
    CHECK(test, broke("accessible_name"));
    fresh(0);
    entry(first_node, sdk_role_button, 0);
    engine.frame.a11y[0].text_length = 0;
    engine.frame.parent[second_node] = first_node;
    entry(second_node, sdk_role_text, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh(0);
    entry(first_node, sdk_role_checkbox, 0);
    engine.frame.a11y[0].text_length = 0;
    engine.frame.parent[second_node] = first_node;
    entry(second_node, sdk_role_text, 0);
    CHECK(test, broke("accessible_name"));
}

static void unnamed_dialogs(ctest_t *test) {
    fresh(0);
    entry(first_node, sdk_role_dialog, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.a11y[0].text_length = 0;
    engine.frame.parent[second_node] = first_node;
    entry(second_node, sdk_role_text, 0);
    CHECK(test, broke("accessible_name"));
    engine.frame.descriptions[engine.frame.description_count++] = (JuiDescription){.node = first_node, .length = 1};
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.description_count = 0;
    engine.frame.a11y[0].flags = sdk_a11y_hidden;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static bool unnamed_row(uint32_t role) {
    fresh(0);
    JuiA11yRow *added = &engine.frame.a11y_rows.rows[engine.frame.a11y_rows.count++];
    *added = (JuiA11yRow){.node = first_node, .role = (uint8_t)role, .text_length = 1};
    bool quiet = invariants_frame(&checks, &engine) == 0;
    added->text_length = 0;
    return quiet && broke("accessible_name");
}

static void unnamed_rows(ctest_t *test) {
    CHECK(test, unnamed_row(sdk_role_checkbox));
    CHECK(test, unnamed_row(sdk_role_option));
    CHECK(test, unnamed_row(sdk_role_treeitem));
    CHECK(test, !unnamed_row(sdk_role_cell));
}

static void target(uint32_t node, uint32_t across, uint32_t width) {
    JuiTarget *added = &engine.frame.targets[engine.frame.target_count++];
    added->node = node;
    added->rect.point = sdk_point(across, sdk_top(engine.frame.point[node]));
    added->rect.size = sdk_size(width, width);
}

static void small_targets(ctest_t *test) {
    fresh(0);
    target(first_node, 0, icon_side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    target(first_node, icon_side, icon_side);
    CHECK(test, broke("target_size"));
    fresh(0);
    target(first_node, 0, button_side);
    target(first_node, button_side, button_side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void unnamed_focus_stops(ctest_t *test) {
    fresh(0);
    entry(first_node, sdk_role_tablist, 0);
    engine.frame.a11y[0].text_length = 0;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    target(first_node, 0, button_side);
    CHECK(test, broke("accessible_name"));
    fresh(0);
    entry(first_node, sdk_role_grid, 0);
    target(first_node, 0, button_side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void under_a_resting_bar(ctest_t *test) {
    fresh(0);
    engine.preferences_record.scroll = records_scroll_desktop;
    engine.frame.row[root_node] = focus_row;
    JuiScroll *scroll = &engine.frame.scrolls[engine.frame.scroll_count++];
    *scroll = (JuiScroll){.node = root_node, .axis = sdk_axis_vertical, .content = far_down};
    scroll->rect = (JuiRect){sdk_point(0, 0), sdk_size(view_side, view_side)};
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.size[second_node] = sdk_size(view_side, side);
    CHECK(test, broke("under_scroll_bar"));
    engine.drag.bar = jui_frame_place(&engine.frame, root_node);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.drag.bar.row = jui_row_none;
    engine.preferences_record.scroll = records_scroll_android;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void phone_targets(ctest_t *test) {
    fresh(invariant_touch | invariant_phone);
    target(first_node, 0, button_side);
    CHECK(test, broke("target_size"));
    fresh(invariant_touch | invariant_phone);
    engine.frame.size[first_node] = sdk_size(button_side, button_side);
    target(first_node, 0, phone_side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void text_under_contrast(ctest_t *test) {
    LooksShade white = {top_level, top_level, top_level};
    LooksShade black = {0.0, 0.0, 0.0};
    LooksShade ink = looks_over(looks_ink(sdk_style_body), white);
    bool on_white = looks_ratio_tenths(ink, white) >= looks_text_tenths;
    LooksShade clear = on_white ? white : black;
    LooksShade faint = looks_over(looks_ink(sdk_style_body), clear);
    faint.red += on_white ? near_step : -near_step;
    faint.green += on_white ? near_step : -near_step;
    faint.blue += on_white ? near_step : -near_step;
    fresh(0);
    text(first_node, sdk_style_body);
    paint_ground(clear);
    CHECK_EQ_U64(test, contrast_findings(), 0);
    fresh(0);
    text(first_node, sdk_style_body);
    paint_ground(faint);
    CHECK_EQ_U64(test, contrast_findings(), 1);
    CHECK(test, strcmp(checks.found[0].rule, "text_contrast") == 0);
    engine.frame.draws[0].node = second_node;
    engine.frame.draws[0].point = engine.frame.point[second_node];
    CHECK_EQ_U64(test, invariants_contrast_plan(&checks, &engine), 0);
    CHECK_EQ_U64(test, checks.found_count, 1);
    fresh(0);
    rect(first_node, sdk_box_button | sdk_variant_disabled << sdk_variant_shift);
    text(first_node, sdk_style_body);
    paint_ground(faint);
    CHECK_EQ_U64(test, contrast_findings(), 0);
}

static void overlapping_texts_nobody_sees(ctest_t *test) {
    fresh(0);
    text(first_node, sdk_style_body);
    text(first_node, sdk_style_strong);
    engine.frame.draws[0].text_length = 0;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.draws[0].text_offset = jui_text_unread;
    CHECK(test, broke("text_overlap"));
}

static void overlapping_texts_of_one_component(ctest_t *test) {
    fresh(0);
    text(first_node, sdk_style_body);
    text(first_node, sdk_style_strong);
    CHECK(test, broke("text_overlap"));
    CHECK_EQ_U64(test, checks.found[0].detail >> overlap_shift, side);
    fresh(0);
    text(first_node, sdk_style_body);
    text(first_node, sdk_style_strong);
    engine.frame.draws[1].point = sdk_point(0, sdk_top(engine.frame.point[first_node]) + side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh(0);
    text(first_node, sdk_style_body);
    text(second_node, sdk_style_body);
    engine.frame.draws[1].point = engine.frame.point[first_node];
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_card_over_a_text_hides_it(ctest_t *test) {
    fresh(0);
    text(first_node, sdk_style_body);
    rect(first_node, sdk_box_card);
    text(first_node, sdk_style_body);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh(0);
    text(first_node, sdk_style_body);
    rect(first_node, sdk_box_button);
    text(first_node, sdk_style_body);
    CHECK(test, broke("text_overlap"));
}

static void ring_and_total(uint32_t hole) {
    fresh(0);
    rect(first_node, 0);
    JuiDraw *arc = &engine.frame.draws[0];
    uint32_t centre = side / 2 * sdk_path_unit;
    arc->kind = jui_draw_arc;
    arc->point = sdk_point(centre, centre + side * sdk_path_unit);
    arc->size = sdk_size(side * sdk_path_unit, hole * sdk_path_unit);
    text(first_node, sdk_style_body);
}

static void a_total_stays_inside_the_hole(ctest_t *test) {
    ring_and_total(side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    ring_and_total(side / 2);
    CHECK(test, broke("total_in_hole"));
    ring_and_total(side / 2);
    engine.frame.draws[1].point = sdk_point(0, side * 3);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_text_over_that_of_a_component_inside(ctest_t *test) {
    fresh(0);
    text(first_node, sdk_style_body);
    text(second_node, sdk_style_body);
    engine.frame.point[second_node] = engine.frame.point[first_node];
    engine.frame.draws[1].point = engine.frame.point[first_node];
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.parent[second_node] = first_node;
    CHECK(test, broke("text_overlap"));
}

static void anchored_panel(uint32_t look) {
    JuiOverlay *overlay = &engine.frame.overlays[engine.frame.overlay_count++];
    memset(overlay, 0, sizeof *overlay);
    overlay->node = first_node;
    overlay->caller = first_node;
    overlay->layer = sdk_overlay_anchored;
    overlay->boxed = 1;
    overlay->box = (JuiRect){engine.frame.point[first_node], engine.frame.size[first_node]};
    overlay->box_style = look;
}

static void anchored_panels_lift(ctest_t *test) {
    fresh(0);
    anchored_panel(sdk_box_card);
    CHECK(test, broke("overlay_separated"));
    CHECK_EQ_U64(test, checks.found[0].detail, sdk_box_card);
    fresh(0);
    anchored_panel(sdk_box_popup);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void one_picture_digest_with_two_pictures(ctest_t *test) {
    fresh(0);
    CHECK_EQ_U64(test, invariants_picture(&checks, &engine, 1, 5), 0);
    CHECK_EQ_U64(test, invariants_picture(&checks, &engine, 2, 6), 0);
    CHECK_EQ_U64(test, invariants_picture(&checks, &engine, 1, 5), 0);
    CHECK_EQ_U64(test, invariants_picture(&checks, &engine, 2, 5), 1);
    CHECK(test, strcmp(checks.found[0].rule, "same_picture") == 0);
}

static void small_icons(ctest_t *test) {
    fresh(0);
    rect(first_node, 0);
    engine.frame.draws[0].kind = jui_draw_icon;
    engine.frame.draws[0].size = sdk_size(icon_floor - 1, icon_floor - 1);
    CHECK(test, broke("icon_readable"));
    CHECK_EQ_U64(test, checks.found[0].detail >> overlap_shift, icon_floor - 1);
    fresh(0);
    rect(first_node, 0);
    engine.frame.draws[0].kind = jui_draw_icon;
    engine.frame.draws[0].size = sdk_size(icon_floor, icon_floor);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void an_icon_is_no_smaller_than_the_letters_of_its_badge(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, large_text));
    fresh(0);
    rect(first_node, 0);
    engine.frame.draws[0].kind = jui_draw_icon;
    engine.frame.draws[0].size = sdk_size(icon_floor, icon_floor);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    text(first_node, sdk_style_badge);
    CHECK(test, broke("icon_readable"));
    CHECK(test, jui_host_theme_restore(&saved));
}

static void past_the_right_edge(uint32_t axis) {
    fresh(invariant_reach);
    JuiFrame *frame = &engine.frame;
    frame->point[first_node] = sdk_point(view_side - side / 2, 0);
    frame->targets[0] = (JuiTarget){.node = first_node, .rect = {frame->point[first_node], frame->size[first_node]}};
    frame->target_count = 1;
    frame->scrolls[0] = (JuiScroll){.node = root_node, .axis = axis};
    frame->scroll_count = 1;
}

static void a_scroll_must_run_along_the_cut(ctest_t *test) {
    past_the_right_edge(sdk_axis_vertical);
    CHECK(test, broke("target_reachable"));
    past_the_right_edge(sdk_axis_horizontal);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void what_scrolls_whole_reaches_its_own_end(ctest_t *test) {
    past_the_right_edge(sdk_axis_horizontal);
    engine.frame.scrolls[0].node = first_node;
    CHECK(test, broke("target_reachable"));
    past_the_right_edge(sdk_axis_horizontal);
    engine.frame.scrolls[0].node = first_node;
    engine.frame.scrolls[0].whole = 1;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_full_frame_is_reported(ctest_t *test) {
    fresh(0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    engine.frame.refused = 3;
    CHECK(test, broke("nothing_refused"));
    CHECK_EQ_U64(test, checks.found[0].detail, 3);
    fresh(0);
    engine.lost_acts = 1;
    CHECK(test, broke("nothing_lost"));
}

CTEST_SUITE("invariants",
            { "under_a_resting_bar", under_a_resting_bar },
            { "a_mouse_in_a_touch_run_may_hover", a_mouse_in_a_touch_run_may_hover },
            { "two_radios_checked_in_one_group", two_radios_checked_in_one_group },
            { "two_tabs_selected_in_one_tablist", two_tabs_selected_in_one_tablist },
            { "selected_item_without_its_box", selected_item_without_its_box },
            { "open_folder_selection_covers_its_own_row", open_folder_selection_covers_its_own_row },
            { "pressed_and_hover_are_exclusive", pressed_and_hover_are_exclusive },
            { "focus_moved_off_the_viewport", focus_moved_off_the_viewport },
            { "focus_without_its_node", focus_without_its_node },
            { "a_focus_from_the_keyboard_is_drawn", a_focus_from_the_keyboard_is_drawn },
            { "a_dialog_has_the_focus_itself", a_dialog_has_the_focus_itself },
            { "a_page_opens_without_red", a_page_opens_without_red },
            { "a_list_without_rows_has_the_focus_itself", a_list_without_rows_has_the_focus_itself },
            { "unnamed_controls", unnamed_controls },
            { "unnamed_dialogs", unnamed_dialogs },
            { "unnamed_rows", unnamed_rows },
            { "small_targets", small_targets },
            { "unnamed_focus_stops", unnamed_focus_stops },
            { "phone_targets", phone_targets },
            { "text_under_contrast", text_under_contrast },
            { "overlapping_texts_nobody_sees", overlapping_texts_nobody_sees },
            { "overlapping_texts_of_one_component", overlapping_texts_of_one_component },
            { "a_card_over_a_text_hides_it", a_card_over_a_text_hides_it },
            { "a_total_stays_inside_the_hole", a_total_stays_inside_the_hole },
            { "a_text_over_that_of_a_component_inside", a_text_over_that_of_a_component_inside },
            { "anchored_panels_lift", anchored_panels_lift },
            { "one_picture_digest_with_two_pictures", one_picture_digest_with_two_pictures },
            { "small_icons", small_icons },
            { "an_icon_is_no_smaller_than_the_letters_of_its_badge", an_icon_is_no_smaller_than_the_letters_of_its_badge },
            { "a_scroll_must_run_along_the_cut", a_scroll_must_run_along_the_cut },
            { "what_scrolls_whole_reaches_its_own_end", what_scrolls_whole_reaches_its_own_end },
            { "a_full_frame_is_reported", a_full_frame_is_reported })
