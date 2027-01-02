#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_gap,
    slot_pad,
    catalog = 1,
    test_hash = 0x5e3b,
    view_width = 300,
    view_height = 400,
    pad_height = 40,
    across = 21,
    inside = 13,
    between = 8,
    pad_top = between + inside,
    below = pad_height + 2 * between + inside,
    pushed = 48,
    further = 5,
    log_cap = 8,
    tap_us = 80000,
    part = across << 16 | inside
};

enum {
    kind_gap,
    kind_pad
};

typedef struct {
    uint32_t kind;
    uint32_t part;
    uint32_t argument;
} Told;

static JuiEngine engine;
static Told told[log_cap];
static uint32_t told_count;
static uint32_t asked;
static uint64_t now;

static const char *const texts[] = {"/push"};

static SdkSize gap_measure(SdkNode node, SdkSize max) {
    return sdk_size(sdk_width(max), (uint32_t)sdk_number(node, sdk_model(0)));
}

static void gap_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

static SdkSize pad_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(sdk_width(max), pad_height);
}

static void pad_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
}

static uint32_t pad_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    if (kind == sdk_event_part) {
        asked++;
        return argument;
    }
    if (kind == sdk_event_parts) {
        return 0;
    }
    if (told_count < log_cap) {
        told[told_count++] = (Told){kind, sdk_pressed_part(), argument};
    }
    return 1;
}

static const SdkComponent components[] = {
    [kind_gap] = {0, gap_measure, gap_paint, 0, 0},
    [kind_pad] = {0, pad_measure, pad_paint, pad_event, 0},
};

static const SdkPackage pads = {
    .abi_hash = sdk_abi_hash, .catalog_hash = test_hash, .component_count = 2, .components = components, .text_count = 1, .texts = texts};

static void screen(void) {
    static const uint32_t children[] = {slot_gap, slot_pad};
    told_count = 0;
    asked = 0;
    now = 1000000;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, catalog, "https://example.org/pads.json", test_hash);
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, 2);
    kit_typed(&engine, slot_gap, catalog, kind_gap);
    kit_typed(&engine, slot_pad, catalog, kind_pad);
    (void)jui_engine_register(&engine, &pads);
    jui_engine_frame(&engine);
}

static void mouse(uint32_t phase, uint32_t top) {
    kit_pointer_at(&engine, phase, (KitPlace){across, top, now += tap_us});
}

static void finger(uint32_t phase, uint32_t top) {
    kit_touch_at(&engine, phase, (KitPlace){across, top, now += tap_us});
}

static void check_press(ctest_t *test, void (*point)(uint32_t phase, uint32_t top)) {
    screen();
    point(records_pointer_down, pad_top);
    uint32_t down = asked;
    kit_data_number(&engine, "/push", pushed);
    jui_engine_frame(&engine);
    point(records_pointer_up, pad_top + further);
    CHECK(test, down > 0 && asked == down);
    CHECK_EQ_U64(test, told_count, 2);
    CHECK_EQ_U64(test, told[0].kind, sdk_event_press);
    CHECK_EQ_U64(test, told[0].part, part);
    CHECK_EQ_U64(test, told[1].kind, sdk_event_release);
    CHECK_EQ_U64(test, told[1].part, part);
}

static void the_part_is_asked_when_the_pointer_comes_down_only(ctest_t *test) {
    check_press(test, mouse);
    check_press(test, finger);
}

static void a_press_on_nothing_has_no_part(ctest_t *test) {
    screen();
    mouse(records_pointer_down, pad_top);
    mouse(records_pointer_up, pad_top);
    CHECK(test, engine.press.part != 0);
    mouse(records_pointer_down, below);
    CHECK_EQ_U64(test, engine.press.part, 0);
}

static void check_lift(ctest_t *test, void (*point)(uint32_t phase, uint32_t top)) {
    screen();
    point(records_pointer_down, pad_top);
    point(records_pointer_up, pad_top + further);
    CHECK_EQ_U64(test, told[1].kind, sdk_event_release);
    CHECK_EQ_U64(test, told[1].argument, (across << 16 | (inside + further)) | 1);
}

static void the_release_tells_where_the_pointer_lifted(ctest_t *test) {
    check_lift(test, mouse);
    check_lift(test, finger);
}

static void a_lift_outside_tells_nothing(ctest_t *test) {
    screen();
    mouse(records_pointer_down, pad_top);
    mouse(records_pointer_up, below + pushed);
    CHECK_EQ_U64(test, told[1].kind, sdk_event_release);
    CHECK_EQ_U64(test, told[1].argument, 0);
}

CTEST_SUITE("press_part",
            { "the_part_is_asked_when_the_pointer_comes_down_only", the_part_is_asked_when_the_pointer_comes_down_only },
            { "a_press_on_nothing_has_no_part", a_press_on_nothing_has_no_part },
            { "the_release_tells_where_the_pointer_lifted", the_release_tells_where_the_pointer_lifted },
            { "a_lift_outside_tells_nothing", a_lift_outside_tells_nothing })
