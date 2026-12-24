#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_gap,
    slot_first,
    slot_second,
    slot_empty,
    slot_menu,
    slot_opener,
    slot_panel,
    slot_field,
    slot_list,
    slot_item,
    catalog = 1,
    test_hash = 0x5e3a,
    view_width = 300,
    view_height = 400,
    pad_height = 40,
    empty_height = 60,
    across = 21,
    inside = 13,
    between = 8,
    second_top = pad_height + 2 * between + inside,
    empty_top = 2 * pad_height + 3 * between + inside,
    row_top = pad_height + between + inside,
    pushed = pad_height + between,
    more = 300,
    further = 5,
    log_cap = 16,
    path_bytes = 32,
    tap_us = 80000,
    held_us = 600000,
    halves = 2
};

enum {
    kind_gap,
    kind_pad,
    kind_empty,
    kind_menu,
    text_push,
    text_off,
    text_open,
    text_slides
};

typedef struct {
    uint32_t slot;
    uint32_t index;
    uint32_t kind;
    uint32_t argument;
} Told;

static JuiEngine engine;
static Told told[log_cap];
static uint32_t told_count;
static uint64_t now;
static char path[path_bytes];

static const char *const texts[] = {"/push", "/off", "/open", "/slides"};

static uint32_t number_of(SdkNode node, uint32_t text) {
    return (uint32_t)sdk_number(node, sdk_model(text - text_push));
}

static SdkSize gap_measure(SdkNode node, SdkSize max) {
    return sdk_size(sdk_width(max), number_of(node, text_push));
}

static SdkSize empty_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(sdk_width(max), empty_height);
}

static void bare_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

static SdkSize pad_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(sdk_width(max), pad_height);
}

static void pad_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_card);
    if (number_of(node, text_off) == 0) {
        sdk_focus(node, point, size);
    }
    if (number_of(node, text_slides) != 0) {
        sdk_drag_area(node, point, size);
    }
}

static uint32_t tell(SdkNode node, uint32_t kind, uint32_t argument) {
    if (told_count < log_cap && kind != sdk_event_part) {
        uint32_t slot = jui_component_slot_id(&engine.tables, engine.frame.row[node]);
        told[told_count++] = (Told){slot, engine.frame.index[node], kind, argument};
    }
    return 1;
}

static void menu_constrain(SdkNode node, SdkSize max) {
    if (number_of(node, text_open) == 0 || max == 0) {
        sdk_hide(sdk_child(node, 1));
        return;
    }
    sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored);
}

static SdkSize menu_measure(SdkNode node, SdkSize max) {
    return max > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
    sdk_place(sdk_child(node, 1), sdk_point(0, number_of(node, text_open)), sdk_size(view_width, pad_height));
}

static uint32_t menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return kind == sdk_event_dismiss ? tell(node, kind, argument) : 0;
}

static const SdkComponent components[] = {
    [kind_gap] = {0, gap_measure, bare_paint, 0, 0},
    [kind_pad] = {0, pad_measure, pad_paint, tell, 0},
    [kind_empty] = {0, empty_measure, bare_paint, 0, 0},
    [kind_menu] = {menu_constrain, menu_measure, menu_paint, menu_event, 0},
};

static const SdkPackage pads = {
    .abi_hash = sdk_abi_hash, .catalog_hash = test_hash, .component_count = 4, .components = components, .text_count = 4, .texts = texts};

static void order(const uint32_t *identifiers, uint32_t count) {
    static char text[path_bytes];
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        snprintf(text, sizeof text, "row-%u", identifiers[i]);
        kit_data_text(&engine, path, text);
    }
}

static void draw(void) {
    jui_engine_frame(&engine);
}

static void parts(void) {
    static const uint32_t menu[] = {slot_opener, slot_panel};
    kit_typed(&engine, slot_gap, catalog, kind_gap);
    kit_typed(&engine, slot_first, catalog, kind_pad);
    kit_typed(&engine, slot_second, catalog, kind_pad);
    kit_typed(&engine, slot_empty, catalog, kind_empty);
    kit_typed(&engine, slot_menu, catalog, kind_menu);
    kit_children(&engine, slot_menu, menu, 2);
    kit_typed(&engine, slot_opener, catalog, kind_empty);
    kit_typed(&engine, slot_panel, catalog, kind_pad);
    kit_component(&engine, slot_field, "field", "TextField");
    kit_bound(&engine, slot_field, "value", "/note");
    kit_component(&engine, slot_list, "list", "Column");
    kit_template(&engine, slot_list, slot_item, "/rows");
    kit_typed(&engine, slot_item, catalog, kind_pad);
}

static void page(const uint32_t *children, uint32_t count) {
    static const uint32_t rows[] = {1, 2, 3};
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, count);
    parts();
    kit_data_text(&engine, "/note", "one two three four five six");
    order(rows, 3);
}

static void screen(const uint32_t *children, uint32_t count) {
    told_count = 0;
    now = 1000000;
    jui_engine_init(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, catalog, "https://example.org/pads.json", test_hash);
    page(children, count);
    jui_engine_register(&engine, &pads);
    draw();
}

static void pads_screen(void) {
    static const uint32_t children[] = {slot_gap, slot_first, slot_second, slot_empty, slot_menu};
    screen(children, 5);
}

static void push(uint32_t height) {
    kit_data_number(&engine, "/push", height);
}

static void slides(void) {
    kit_data_number(&engine, "/slides", 1);
    draw();
}

static void mouse(uint32_t phase, uint32_t top) {
    kit_pointer_at(&engine, phase, (KitPlace){across, top, now += tap_us});
}

static void finger(uint32_t phase, uint32_t top) {
    kit_touch_at(&engine, phase, (KitPlace){across, top, now += tap_us});
}

static uint32_t times(uint32_t kind) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < told_count; i++) {
        count += told[i].kind == kind ? 1 : 0;
    }
    return count;
}

static void check_told(ctest_t *test, uint32_t place, Told wanted) {
    CHECK(test, told_count > place);
    CHECK_EQ_U64(test, told[place].slot, wanted.slot);
    CHECK_EQ_U64(test, told[place].index, wanted.index);
    CHECK_EQ_U64(test, told[place].kind, wanted.kind);
    CHECK_EQ_U64(test, told[place].argument, wanted.argument);
}

static Told second_told(uint32_t kind) {
    return (Told){slot_second, jui_row_none, kind, sdk_point(across, inside)};
}

static void a_press_goes_to_what_the_person_saw(ctest_t *test) {
    pads_screen();
    push(pushed);
    mouse(records_pointer_down, second_top);
    check_told(test, 0, second_told(sdk_event_press));
    CHECK_EQ_U64(test, told_count, 1);
}

static void a_move_before_the_press_changes_nothing(ctest_t *test) {
    pads_screen();
    push(pushed);
    mouse(records_pointer_move, second_top);
    mouse(records_pointer_down, second_top);
    check_told(test, 0, second_told(sdk_event_press));
}

static void a_finger_that_taps_goes_there_too(ctest_t *test) {
    pads_screen();
    push(pushed);
    finger(records_pointer_down, second_top);
    finger(records_pointer_up, second_top);
    check_told(test, 0, second_told(sdk_event_press));
    CHECK_EQ_U64(test, times(sdk_event_release), 1);
    pads_screen();
    push(view_height);
    finger(records_pointer_down, second_top);
    finger(records_pointer_up, second_top);
    check_told(test, 0, second_told(sdk_event_press));
}

static void a_finger_that_slides_goes_there_too(ctest_t *test) {
    pads_screen();
    slides();
    push(pushed);
    finger(records_pointer_down, second_top);
    CHECK_EQ_U64(test, told_count, 0);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){across + halves * further, second_top, now += tap_us});
    check_told(test, 0, second_told(sdk_event_press));
    check_told(test, 1, (Told){slot_second, jui_row_none, sdk_event_drag, sdk_point(across + halves * further, 0)});
}

static void a_right_press_goes_there_too(ctest_t *test) {
    pads_screen();
    push(pushed);
    kit_right_press(&engine, across, second_top);
    check_told(test, 0, second_told(sdk_event_context));
}

static void a_drag_begins_on_what_was_pressed(ctest_t *test) {
    pads_screen();
    slides();
    push(pushed);
    mouse(records_pointer_down, second_top);
    mouse(records_pointer_move, second_top + pushed + further);
    check_told(test, 1, (Told){slot_second, jui_row_none, sdk_event_drag, sdk_point(across, inside + further)});
}

static void a_press_with_no_news_is_as_before(ctest_t *test) {
    pads_screen();
    mouse(records_pointer_down, second_top);
    check_told(test, 0, second_told(sdk_event_press));
    mouse(records_pointer_up, second_top);
    check_told(test, 1, (Told){slot_second, jui_row_none, sdk_event_release, 1});
}

static void an_item_with_an_id_is_followed(ctest_t *test) {
    static const uint32_t children[] = {slot_list};
    static const uint32_t after[] = {3, 9, 2, 1};
    screen(children, 1);
    order(after, 4);
    mouse(records_pointer_down, row_top);
    check_told(test, 0, (Told){slot_item, 2, sdk_event_press, sdk_point(across, inside)});
}

static void what_is_gone_is_not_pressed(ctest_t *test) {
    static const uint32_t children[] = {slot_list};
    static const uint32_t after[] = {1, 3};
    screen(children, 1);
    order(after, 2);
    mouse(records_pointer_down, row_top);
    mouse(records_pointer_up, row_top);
    CHECK_EQ_U64(test, told_count, 0);
    screen(children, 1);
    order(after, 2);
    finger(records_pointer_down, row_top);
    finger(records_pointer_up, row_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void what_is_switched_off_is_not_pressed(ctest_t *test) {
    pads_screen();
    kit_data_number(&engine, "/off", 1);
    mouse(records_pointer_down, second_top);
    mouse(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void what_a_new_panel_covers_is_not_pressed(ctest_t *test) {
    pads_screen();
    kit_data_number(&engine, "/open", pad_height);
    mouse(records_pointer_down, second_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void a_press_on_nothing_presses_nothing_new(ctest_t *test) {
    pads_screen();
    kit_data_number(&engine, "/open", more);
    draw();
    mouse(records_pointer_down, second_top);
    mouse(records_pointer_up, second_top);
    CHECK(test, engine.focus.row != jui_row_none);
    draw();
    told_count = 0;
    push(pushed);
    mouse(records_pointer_down, empty_top);
    CHECK_EQ_U64(test, times(sdk_event_press), 0);
    CHECK_EQ_U64(test, times(sdk_event_dismiss), 1);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
}

static void a_press_on_nothing_still_scrolls(ctest_t *test) {
    pads_screen();
    push(more);
    draw();
    push(more + pushed);
    finger(records_pointer_down, more + empty_top - pad_height);
    CHECK(test, engine.drag.pressed);
    finger(records_pointer_move, more);
    CHECK(test, engine.drag.dragging);
    CHECK_EQ_U64(test, times(sdk_event_press), 0);
}

static uint32_t caret_after(uint32_t height) {
    static const uint32_t children[] = {slot_gap, slot_field};
    screen(children, 2);
    KitPlace place = {across * 3, sdk_top(engine.frame.targets[0].rect.point) + sdk_height(engine.frame.targets[0].rect.size) / halves, 1};
    push(height);
    kit_pointer_at(&engine, records_pointer_down, place);
    return engine.focus.row != jui_row_none ? engine.focus.caret : jui_row_none;
}

static void a_caret_lands_where_it_was_put(ctest_t *test) {
    uint32_t still = caret_after(0);
    CHECK(test, still != jui_row_none && still > 0);
    CHECK_EQ_U64(test, caret_after(pushed), still);
    CHECK_EQ_U64(test, caret_after(more), still);
}

static void anew(bool drawn) {
    static const uint32_t children[] = {slot_gap, slot_second, slot_first, slot_empty, slot_menu};
    told_count = 0;
    kit_delete(&engine);
    page(children, 5);
    if (drawn) {
        draw();
    }
}

static void a_lift_on_a_new_page_presses_nothing(ctest_t *test) {
    pads_screen();
    finger(records_pointer_down, second_top);
    anew(true);
    CHECK_EQ_U64(test, engine.frame.targets[1].rect.point, sdk_point(0, pad_height + 2 * between));
    finger(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
    finger(records_pointer_down, second_top);
    anew(false);
    finger(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void a_press_on_a_page_that_went_presses_nothing(ctest_t *test) {
    pads_screen();
    anew(false);
    mouse(records_pointer_down, second_top);
    mouse(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
    anew(false);
    finger(records_pointer_down, second_top);
    draw();
    finger(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void open_page(bool drawn) {
    pads_screen();
    anew(false);
    kit_data_number(&engine, "/open", more);
    if (drawn) {
        draw();
    }
}

static void a_press_on_a_page_that_went_closes_nothing(ctest_t *test) {
    open_page(true);
    mouse(records_pointer_down, second_top);
    CHECK_EQ_U64(test, times(sdk_event_dismiss), 1);
    open_page(false);
    mouse(records_pointer_down, second_top);
    mouse(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
    open_page(false);
    finger(records_pointer_down, second_top);
    finger(records_pointer_up, second_top);
    CHECK_EQ_U64(test, told_count, 0);
}

static void a_mouse_lift_on_a_new_page_releases_nothing(ctest_t *test) {
    pads_screen();
    slides();
    mouse(records_pointer_down, second_top);
    anew(true);
    slides();
    mouse(records_pointer_move, second_top + further);
    mouse(records_pointer_up, second_top + further);
    CHECK_EQ_U64(test, told_count, 0);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
}

typedef void (*Points)(uint32_t phase, uint32_t top);

static void check_held(ctest_t *test, Points points, bool pushed_first) {
    pads_screen();
    if (pushed_first) {
        push(pushed);
    }
    points(records_pointer_down, second_top);
    push(pushed);
    now += held_us;
    points(records_pointer_move, second_top);
    CHECK_EQ_U64(test, times(sdk_event_context), 1);
    CHECK_EQ_U64(test, told[told_count - 1].slot, slot_second);
}

static void what_a_text_pushed_is_held_by_a_finger(ctest_t *test) {
    check_held(test, finger, true);
    check_held(test, finger, false);
}

static void what_a_text_pushed_is_held_by_a_mouse(ctest_t *test) {
    check_held(test, mouse, true);
    check_held(test, mouse, false);
}

CTEST_SUITE("shown_press",
            { "a_finger_that_slides_goes_there_too", a_finger_that_slides_goes_there_too },
            { "a_press_goes_to_what_the_person_saw", a_press_goes_to_what_the_person_saw },
            { "a_move_before_the_press_changes_nothing", a_move_before_the_press_changes_nothing },
            { "a_finger_that_taps_goes_there_too", a_finger_that_taps_goes_there_too },
            { "a_right_press_goes_there_too", a_right_press_goes_there_too },
            { "a_drag_begins_on_what_was_pressed", a_drag_begins_on_what_was_pressed },
            { "a_press_with_no_news_is_as_before", a_press_with_no_news_is_as_before },
            { "an_item_with_an_id_is_followed", an_item_with_an_id_is_followed },
            { "what_is_gone_is_not_pressed", what_is_gone_is_not_pressed },
            { "what_is_switched_off_is_not_pressed", what_is_switched_off_is_not_pressed },
            { "what_a_new_panel_covers_is_not_pressed", what_a_new_panel_covers_is_not_pressed },
            { "a_press_on_nothing_presses_nothing_new", a_press_on_nothing_presses_nothing_new },
            { "a_press_on_nothing_still_scrolls", a_press_on_nothing_still_scrolls },
            { "a_caret_lands_where_it_was_put", a_caret_lands_where_it_was_put },
            { "a_lift_on_a_new_page_presses_nothing", a_lift_on_a_new_page_presses_nothing },
            { "a_press_on_a_page_that_went_presses_nothing", a_press_on_a_page_that_went_presses_nothing },
            { "a_press_on_a_page_that_went_closes_nothing", a_press_on_a_page_that_went_closes_nothing },
            { "a_mouse_lift_on_a_new_page_releases_nothing", a_mouse_lift_on_a_new_page_releases_nothing },
            { "what_a_text_pushed_is_held_by_a_finger", what_a_text_pushed_is_held_by_a_finger },
            { "what_a_text_pushed_is_held_by_a_mouse", what_a_text_pushed_is_held_by_a_mouse })
