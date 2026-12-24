#include <stdio.h>

#include "core/components/basic/basic.h"
#include "core/frame/identity.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_note,
    slot_pay,
    slot_label,
    slot_name,
    slot_front,
    texts = 12,
    name_bytes = 16,
    view_width = 320,
    view_height = 200,
    first_sum = 10,
    next_sum = 99,
    frame_us = 16000,
    second_us = 1000000,
    tap_us = 60000,
    soon_us = 250000,
    later_us = 600000,
    across = 21,
    usage_enter = records_key_named_base + records_named_enter,
    usage_tab = records_key_named_base + records_named_tab,
    halves = 2,
    resends = 6
};

static JuiEngine engine;
static uint64_t now;

static void step(uint64_t span) {
    now += span;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
}

static void button(void) {
    kit_component(&engine, slot_pay, "pay", "Button");
    kit_child_at(&engine, slot_pay, "child", slot_label);
    kit_action(&engine, slot_pay, "pay", "/sum");
}

static void page(void) {
    static const uint32_t children[] = {slot_note, slot_name, slot_pay};
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 3);
    kit_component(&engine, slot_note, "note", "Text");
    kit_bound(&engine, slot_note, "text", "/note");
    kit_component(&engine, slot_name, "name", "TextField");
    kit_text(&engine, slot_name, "label", "Name");
    kit_bound(&engine, slot_name, "value", "/sum");
    button();
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Pay");
    kit_data_text(&engine, "/note", "One line");
    kit_data_number(&engine, "/sum", first_sum);
}

static uint32_t pay_target(void) {
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        if (engine.frame.targets[i].node == kit_node_of(&engine, slot_pay)) {
            return i;
        }
    }
    return 0;
}

static uint32_t middle(uint32_t target) {
    JuiRect rect = engine.frame.targets[target].rect;
    return sdk_top(rect.point) + sdk_height(rect.size) / halves;
}

static uint32_t pay_identity(void) {
    return jui_frame_identity(&engine.frame, kit_node_of(&engine, slot_pay));
}

static void screen(void) {
    now = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, view_width, view_height);
    page();
    step(second_us);
    step(second_us);
    jui_engine_outbox_clear(&engine);
}

static bool said_changed(void) {
    return engine.notices[engine.surface].said == jui_said_changed;
}

static uint32_t sent(void) {
    uint32_t count = engine.action_count;
    engine.action_count = 0;
    return count;
}

static void texts_in_front(void) {
    uint32_t children[texts + 2] = {0};
    for (uint32_t i = 0; i < texts; i++) {
        char name[name_bytes];
        snprintf(name, sizeof name, "front-%u", i);
        kit_component(&engine, slot_front + i, name, "Text");
        kit_text(&engine, slot_front + i, "text", "News");
        children[i] = slot_front + i;
    }
    children[texts] = slot_name;
    children[texts + 1] = slot_pay;
    kit_children(&engine, slot_root, children, texts + 2);
}

static void a_reader_reaches_what_was_pushed_out(ctest_t *test) {
    screen();
    uint32_t pay = pay_identity();
    texts_in_front();
    kit_a11y(&engine, pay, records_a11y_activate);
    CHECK_EQ_U64(test, sent(), 1);
    screen();
    texts_in_front();
    step(frame_us);
    CHECK(test, middle(pay_target()) > view_height);
}

static void a_reader_is_told_that_the_value_changed(ctest_t *test) {
    screen();
    uint32_t pay = pay_identity();
    kit_data_number(&engine, "/sum", next_sum);
    kit_a11y(&engine, pay, records_a11y_activate);
    CHECK_EQ_U64(test, sent(), 0);
    CHECK(test, said_changed());
    step(second_us);
    kit_a11y(&engine, pay, records_a11y_activate);
    CHECK_EQ_U64(test, sent(), 1);
    CHECK(test, !said_changed());
}

static uint32_t pay_while_it_changes(double sum) {
    uint32_t top = middle(pay_target());
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){across, top, now});
    kit_data_number(&engine, "/sum", sum);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
    step(second_us);
    return sent();
}

static void the_press_after_a_refusal_goes_through_once(ctest_t *test) {
    screen();
    for (uint32_t round = 0; round < 4; round++) {
        CHECK_EQ_U64(test, pay_while_it_changes(next_sum + round), round % 2);
    }
    CHECK_EQ_U64(test, pay_while_it_changes(first_sum), 0);
    step(jui_meant_told_us);
    CHECK_EQ_U64(test, pay_while_it_changes(next_sum), 0);
}

static void a_press_elsewhere_makes_the_check_fresh(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, pay_while_it_changes(next_sum), 0);
    uint32_t other = pay_target() - 1;
    kit_click(&engine, across, middle(other));
    step(second_us);
    CHECK_EQ_U64(test, pay_while_it_changes(first_sum), 0);
}

static uint32_t errors(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < outbox.length && records_check(outbox.bytes + offset, outbox.length - offset) > 0;) {
        const void *view = outbox.bytes + offset;
        const RecordsHeader *header = view;
        count += header->kind == records_kind_error ? 1 : 0;
        offset += header->length;
    }
    return count;
}

static uint32_t tap_at(uint64_t after, bool finger) {
    KitPlace place = {across, middle(pay_target()), now + after};
    KitPlace lifted = {across, place.top, place.time + tap_us};
    JuiApplyStatus (*play)(JuiEngine *, uint32_t, KitPlace) = finger ? kit_touch_at : kit_pointer_at;
    play(&engine, records_pointer_down, place);
    play(&engine, records_pointer_up, lifted);
    return sent();
}

static void half_a_second(ctest_t *test, bool finger) {
    screen();
    kit_data_number(&engine, "/sum", next_sum);
    CHECK_EQ_U64(test, tap_at(0, finger), 0);
    CHECK_EQ_U64(test, tap_at(soon_us, finger), 0);
    CHECK(test, said_changed());
    CHECK_EQ_U64(test, errors(), 1);
    CHECK_EQ_U64(test, tap_at(later_us, finger), 1);
    CHECK(test, !said_changed());
}

static void a_double_click_does_not_go_past_a_refusal(ctest_t *test) {
    half_a_second(test, false);
    half_a_second(test, true);
}

static uint32_t enter_at(uint64_t after, bool repeated) {
    kit_key_at(&engine, usage_enter, repeated, now + after);
    return sent();
}

static void a_held_key_never_sends_after_a_refusal(ctest_t *test) {
    screen();
    kit_key(&engine, usage_tab, 0);
    kit_key(&engine, usage_tab, 0);
    step(second_us);
    kit_data_number(&engine, "/sum", next_sum);
    CHECK_EQ_U64(test, enter_at(0, false), 0);
    CHECK_EQ_U64(test, enter_at(soon_us, true), 0);
    CHECK_EQ_U64(test, enter_at(later_us, true), 0);
    CHECK_EQ_U64(test, enter_at(jui_meant_told_us + soon_us, true), 0);
    CHECK_EQ_U64(test, errors(), 1);
    CHECK_EQ_U64(test, enter_at(later_us, false), 1);
}

static void grows_while_held(ctest_t *test, bool finger) {
    JuiApplyStatus (*play)(JuiEngine *, uint32_t, KitPlace) = finger ? kit_touch_at : kit_pointer_at;
    screen();
    play(&engine, records_pointer_down, (KitPlace){across, middle(pay_target()), now});
    for (uint32_t round = 0; round < resends; round++) {
        char path[name_bytes];
        snprintf(path, sizeof path, "/log/%u", round);
        button();
        kit_data_text(&engine, path, "Line");
        kit_data_number(&engine, "/other", round);
        step(frame_us);
    }
    play(&engine, records_pointer_up, (KitPlace){across, middle(pay_target()), now});
    CHECK_EQ_U64(test, sent(), 1);
    CHECK(test, !said_changed());
}

static void a_button_sent_again_while_held_still_acts(ctest_t *test) {
    grows_while_held(test, false);
    grows_while_held(test, true);
}

CTEST_SUITE("meant", { "a_button_sent_again_while_held_still_acts", a_button_sent_again_while_held_still_acts },
            { "a_double_click_does_not_go_past_a_refusal", a_double_click_does_not_go_past_a_refusal },
            { "a_held_key_never_sends_after_a_refusal", a_held_key_never_sends_after_a_refusal },
            { "a_reader_reaches_what_was_pushed_out", a_reader_reaches_what_was_pushed_out },
            { "a_reader_is_told_that_the_value_changed", a_reader_is_told_that_the_value_changed },
            { "the_press_after_a_refusal_goes_through_once", the_press_after_a_refusal_goes_through_once },
            { "a_press_elsewhere_makes_the_check_fresh", a_press_elsewhere_makes_the_check_fresh })
