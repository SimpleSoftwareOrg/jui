#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"
#include "protocol/protocol.h"

enum {
    input_bytes = 8192,
    width = 390,
    height = 600,
    across = 195,
    halves = 2,
    frame_us = 16000,
    tap_us = 60000,
    settled_us = 1000000
};

typedef struct {
    const char *surface;
    const char *kind;
    const char *name;
    const char *sends;
    bool pushed;
    bool held;
} Page;

static JuiEngine engine;
static Protocol protocol;
static char input[input_bytes];
static uint32_t used;
static uint64_t now;

static const Page first = {"one", "Button", "shifts", "go_shifts", false, false};
static const Page others[] = {{"two", "Button", "pay", "go_pay", false, false},
                              {"two", "Button", "shifts", "go_pay", false, false},
                              {"two", "CheckBox", "shifts", "none", false, false}};

static void put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (used + length < sizeof input) {
        memcpy(input + used, text, length);
        used += length;
    }
}

static void hand_over(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    for (uint32_t offset = 0; offset < length;) {
        JuiBytes record = {records + offset, records_check(records + offset, length - offset)};
        (void)jui_engine_apply(&engine, record);
        offset += record.length;
    }
    protocol_records_drained(&protocol, length);
    (void)protocol_json(&protocol, &length);
    protocol_json_drained(&protocol, length);
}

static void arrives(void) {
    uint32_t done = 0;
    while (done < used) {
        done += protocol_feed(&protocol, (const uint8_t *)input + done, used - done);
        hand_over();
    }
    used = 0;
}

static void put_page(const Page *page) {
    ProtocolConfig config = protocol_config_default();
    put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"");
    put(page->surface);
    put("\",\"catalogId\":\"");
    put(config.catalogs[0]->catalog_id);
    put("\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    put(page->pushed ? "\"above\"," : "");
    put("\"button\"]},{\"id\":\"above\",\"component\":\"Text\",\"text\":\"Above\"},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go\"},");
    put("{\"id\":\"button\",\"component\":\"Column\",\"children\":[\"");
    put(page->name);
    put("\"]},{\"id\":\"");
    put(page->name);
    put("\",\"component\":\"");
    put(page->kind);
    bool button = strcmp(page->kind, "Button") == 0;
    put(page->held ? "\",\"checks\":[{\"condition\":{\"path\":\"/filled\"},\"message\":\"Fill it\"}],\"weight\":1,\"tone\":\"" : "");
    put(button ? "\",\"child\":\"label\",\"action\"" : "\",\"label\":\"Go\",\"value\":false,\"unused\"");
    put(":{\"event\":{\"name\":\"");
    put(page->sends);
    put("\"}}}]}}\n");
}

static void put_gone(const char *surface) {
    put("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"");
    put(surface);
    put("\"}}\n");
}

static void step(uint64_t span) {
    now += span;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
}

static void start(void) {
    ProtocolConfig config = protocol_config_default();
    used = 0;
    now = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    protocol_open(&protocol, &config);
    put_page(&first);
    arrives();
    step(settled_us);
    step(settled_us);
    jui_engine_outbox_clear(&engine);
}

static void replaced_by(const Page *page) {
    put_page(page);
    put_gone(first.surface);
    arrives();
    step(frame_us);
}

static uint32_t sent(const char *name) {
    JuiBytes out = jui_engine_outbox(&engine);
    uint32_t length = (uint32_t)strlen(name);
    uint32_t count = 0;
    for (uint32_t i = 0; i + length <= out.length; i++) {
        count += memcmp(out.bytes + i, name, length) == 0 ? 1 : 0;
    }
    return count;
}

static uint32_t button_top(void) {
    JuiRect rect = engine.frame.targets[0].rect;
    return sdk_top(rect.point) + sdk_height(rect.size) / halves;
}

static void tap(uint32_t top, uint64_t after) {
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + after});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + after + tap_us});
    step(after + tap_us);
}

static void quiet(ctest_t *test) {
    CHECK_EQ_U64(test, engine.notices[engine.surface].said, jui_said_nothing);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

static void the_same_button_of_the_next_page_takes_the_tap(ctest_t *test) {
    static const Page next[] = {{"two", "Button", "shifts", "go_shifts", false, false}, {"two", "Button", "shifts", "go_shifts", true, false}};
    for (uint32_t i = 0; i < sizeof next / sizeof next[0]; i++) {
        start();
        uint32_t top = button_top();
        replaced_by(&next[i]);
        tap(top, frame_us);
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        quiet(test);
    }
}

static void a_finger_that_rests_while_the_page_is_replaced_still_counts(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", true, false};
    start();
    uint32_t top = button_top();
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
    step(frame_us);
    replaced_by(&next);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
    step(tap_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 1);
    quiet(test);
}

static void a_lift_between_the_new_page_and_the_end_of_the_old_one_counts(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", true, false};
    for (uint32_t drawn = 0; drawn < halves; drawn++) {
        start();
        uint32_t top = button_top();
        kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
        step(frame_us);
        put_page(&next);
        arrives();
        if (drawn != 0) {
            step(frame_us);
        }
        kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        put_gone(first.surface);
        arrives();
        step(tap_us);
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        quiet(test);
    }
}

static void a_lift_before_the_new_page_is_drawn_counts(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", true, false};
    start();
    uint32_t top = button_top();
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
    step(frame_us);
    put_page(&next);
    put_gone(first.surface);
    arrives();
    kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
    step(tap_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 1);
    quiet(test);
}

static void a_tap_that_begins_between_the_two_pages_counts(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", true, false};
    start();
    uint32_t top = button_top();
    put_page(&next);
    arrives();
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
    put_gone(first.surface);
    arrives();
    kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + frame_us + tap_us});
    step(tap_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 1);
    quiet(test);
}

static void a_mouse_press_is_carried_too(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    start();
    uint32_t top = button_top();
    replaced_by(&next);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){across, top, now + frame_us + tap_us});
    step(tap_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 1);
    quiet(test);
}

static void a_double_tap_is_not_carried_to_the_next_page(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    for (uint32_t rests = 0; rests < halves; rests++) {
        start();
        uint32_t top = button_top();
        tap(top, frame_us);
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        if (rests != 0) {
            kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
            step(frame_us);
            replaced_by(&next);
            kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
            step(tap_us);
        } else {
            replaced_by(&next);
            tap(top, frame_us);
        }
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        quiet(test);
        tap(top, settled_us);
        CHECK_EQ_U64(test, sent("go_shifts"), 2);
    }
}


static void another_button_never_takes_the_tap(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        start();
        uint32_t top = button_top();
        replaced_by(&others[i]);
        tap(top, frame_us);
        CHECK_EQ_U64(test, sent("go_"), 0);
        start();
        kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + frame_us});
        step(frame_us);
        replaced_by(&others[i]);
        kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + tap_us});
        step(tap_us);
        CHECK_EQ_U64(test, sent("go_"), 0);
    }
}

static void a_button_that_went_with_its_page_says_nothing(ctest_t *test) {
    static const Page next = {"two", "Button", "pay", "go_pay", false, false};
    start();
    uint32_t top = button_top();
    replaced_by(&next);
    tap(top, frame_us);
    quiet(test);
    tap(top, settled_us);
    CHECK_EQ_U64(test, sent("go_pay"), 1);
    quiet(test);
}

static void feed_only(void) {
    uint32_t done = 0;
    while (done < used) {
        uint32_t taken = protocol_feed(&protocol, (const uint8_t *)input + done, used - done);
        if (taken == 0) {
            break;
        }
        done += taken;
    }
    used = 0;
}

static uint32_t agent_gets(const char *name) {
    JuiBytes out = jui_engine_outbox(&engine);
    (void)protocol_receive(&protocol, out.bytes, out.length);
    jui_engine_outbox_clear(&engine);
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&protocol, &length);
    uint32_t size = (uint32_t)strlen(name);
    uint32_t count = 0;
    for (uint32_t i = 0; i + size <= length; i++) {
        count += memcmp(json + i, name, size) == 0 ? 1 : 0;
    }
    protocol_json_drained(&protocol, length);
    return count;
}

static void taps_cross(const Page *next, uint32_t taps) {
    start();
    uint32_t top = button_top();
    for (uint32_t i = 0; i < taps; i++) {
        tap(top, frame_us);
    }
    put_page(next);
    put_gone(first.surface);
    feed_only();
}

static void a_tap_that_crosses_the_new_page_on_its_way_is_sent_from_there(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", true, false};
    for (uint32_t taps = 1; taps <= halves; taps++) {
        taps_cross(&next, taps);
        CHECK_EQ_U64(test, agent_gets("go_shifts"), 0);
        hand_over();
        CHECK_EQ_U64(test, sent("go_shifts"), 1);
        CHECK_EQ_U64(test, agent_gets("\"surfaceId\":\"two\""), 1);
        hand_over();
        step(frame_us);
        CHECK_EQ_U64(test, sent("go_shifts"), 0);
        quiet(test);
    }
}

static void told_lost(uint32_t action) {
    _Alignas(records_align) uint8_t bytes[records_align * records_align];
    RecordsWriter writer;
    records_writer_open(&writer, bytes, sizeof bytes, 1);
    RecordsError *record = records_writer_start(&writer, records_kind_error, action);
    record->code = records_code_act_lost;
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    (void)records_writer_finish(&writer);
    (void)jui_engine_apply(&engine, (JuiBytes){bytes, writer.used});
}

static void a_loss_that_is_told_twice_sends_once(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    start();
    tap(button_top(), frame_us);
    uint32_t action = engine.writer.sequence - 1;
    replaced_by(&next);
    jui_engine_outbox_clear(&engine);
    told_lost(action);
    told_lost(action);
    CHECK_EQ_U64(test, sent("go_shifts"), 1);
}

static void a_lost_tap_is_not_sent_after_a_newer_one(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    start();
    tap(button_top(), frame_us);
    uint32_t action = engine.writer.sequence - 1;
    replaced_by(&next);
    tap(button_top(), settled_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 2);
    told_lost(action);
    CHECK_EQ_U64(test, sent("go_shifts"), 2);
}

static void a_triple_tap_counts_once(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    for (uint32_t arrived = 0; arrived < halves; arrived++) {
        start();
        uint32_t action = engine.writer.sequence;
        uint32_t top = button_top();
        for (uint32_t i = 0; i <= halves; i++) {
            tap(top, frame_us);
        }
        replaced_by(&next);
        jui_engine_outbox_clear(&engine);
        for (uint32_t i = arrived; i <= halves; i++) {
            told_lost(action + i);
        }
        CHECK_EQ_U64(test, sent("go_shifts"), 1 - arrived);
    }
}

static void a_lost_tap_is_not_sent_after_typing_or_a_long_time(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, false};
    for (uint32_t typed = 0; typed < halves; typed++) {
        start();
        tap(button_top(), frame_us);
        uint32_t action = engine.writer.sequence - 1;
        replaced_by(&next);
        jui_engine_outbox_clear(&engine);
        if (typed != 0) {
            (void)kit_key(&engine, sdk_key_tab, 0);
        } else {
            step(settled_us);
            step(settled_us);
        }
        told_lost(action);
        CHECK_EQ_U64(test, sent("go_shifts"), 0);
    }
}

static void a_button_that_may_not_act_does_not_send_a_lost_tap(ctest_t *test) {
    static const Page next = {"two", "Button", "shifts", "go_shifts", false, true};
    taps_cross(&next, 1);
    CHECK_EQ_U64(test, agent_gets("go_shifts"), 0);
    engine.focus.row = jui_row_none;
    JuiFocus focus = engine.focus;
    hand_over();
    step(frame_us);
    CHECK_EQ_U64(test, sent("go_shifts"), 0);
    CHECK_EQ_U64(test, engine.focus.row, focus.row);
    CHECK(test, !engine.tried.waits);
}

static void a_page_deleted_before_the_next_one_comes(ctest_t *test) {
    static const Page other = {"one", "Button", "erase", "go_shifts", false, false};
    static const Page same = {"one", "Button", "shifts", "go_shifts", false, false};
    const Page *pages[] = {&other, &same};
    for (uint32_t i = 0; i < halves; i++) {
        start();
        tap(button_top(), frame_us);
        put_gone(first.surface);
        put_page(pages[i]);
        feed_only();
        CHECK_EQ_U64(test, agent_gets("go_shifts"), 0);
        hand_over();
        step(frame_us);
        CHECK_EQ_U64(test, sent("go_shifts"), i);
    }
}

static void a_tap_that_crosses_another_page_is_not_sent(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        taps_cross(&others[i], 1);
        CHECK_EQ_U64(test, agent_gets("go_shifts"), 0);
        hand_over();
        step(frame_us);
        CHECK_EQ_U64(test, sent("go_"), 0);
        quiet(test);
    }
}

CTEST_SUITE("page_replaced",
            {"a_tap_that_crosses_the_new_page_on_its_way_is_sent_from_there", a_tap_that_crosses_the_new_page_on_its_way_is_sent_from_there},
            {"a_loss_that_is_told_twice_sends_once", a_loss_that_is_told_twice_sends_once},
            {"a_lost_tap_is_not_sent_after_a_newer_one", a_lost_tap_is_not_sent_after_a_newer_one},
            {"a_triple_tap_counts_once", a_triple_tap_counts_once},
            {"a_lost_tap_is_not_sent_after_typing_or_a_long_time", a_lost_tap_is_not_sent_after_typing_or_a_long_time},
            {"a_button_that_may_not_act_does_not_send_a_lost_tap", a_button_that_may_not_act_does_not_send_a_lost_tap},
            {"a_page_deleted_before_the_next_one_comes", a_page_deleted_before_the_next_one_comes},
            {"a_tap_that_crosses_another_page_is_not_sent", a_tap_that_crosses_another_page_is_not_sent},
            {"the_same_button_of_the_next_page_takes_the_tap", the_same_button_of_the_next_page_takes_the_tap},
            {"a_finger_that_rests_while_the_page_is_replaced_still_counts", a_finger_that_rests_while_the_page_is_replaced_still_counts},
            {"a_lift_between_the_new_page_and_the_end_of_the_old_one_counts", a_lift_between_the_new_page_and_the_end_of_the_old_one_counts},
            {"a_lift_before_the_new_page_is_drawn_counts", a_lift_before_the_new_page_is_drawn_counts},
            {"a_tap_that_begins_between_the_two_pages_counts", a_tap_that_begins_between_the_two_pages_counts},
            {"a_mouse_press_is_carried_too", a_mouse_press_is_carried_too},
            {"a_double_tap_is_not_carried_to_the_next_page", a_double_tap_is_not_carried_to_the_next_page},
            {"another_button_never_takes_the_tap", another_button_never_takes_the_tap},
            {"a_button_that_went_with_its_page_says_nothing", a_button_that_went_with_its_page_says_nothing})
