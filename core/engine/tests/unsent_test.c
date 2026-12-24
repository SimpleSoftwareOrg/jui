#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_send,
    slot_word,
    width = 360,
    height = 460,
    middle = 20,
    full_text = 4096,
    fields = 4,
    message_bytes = 96
};

static const char *const paths[fields] = {"/form/a", "/form/b", "/form/c", "/form/d"};
static JuiEngine engine;
static char text[full_text + 1];
static char told[message_bytes];
static uint32_t errors;
static uint32_t actions;

static void page(uint32_t full) {
    static const uint32_t root[] = {slot_send};
    static const uint32_t send[] = {slot_word};
    memset(text, 'a', full_text);
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_component(&engine, slot_send, "send", "Button");
    kit_children(&engine, slot_send, send, 1);
    kit_component(&engine, slot_word, "word", "Text");
    kit_text(&engine, slot_word, "text", "Send");
    kit_action(&engine, slot_send, "send", "/form");
    for (uint32_t i = 0; i < fields; i++) {
        kit_data_text(&engine, paths[i], i < full ? text : "");
    }
    jui_engine_frame(&engine);
}

static void start(uint32_t full) {
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    page(full);
}

static void taken(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    errors = 0;
    actions = 0;
    memset(told, 0, sizeof told);
    for (uint32_t offset = 0; offset < outbox.length && records_check(outbox.bytes + offset, outbox.length - offset) > 0;) {
        const RecordsError *error = (const void *)(outbox.bytes + offset);
        actions += error->header.kind == records_kind_action ? 1 : 0;
        if (error->header.kind == records_kind_error) {
            errors++;
            memcpy(told, records_span_bytes(&error->header, error->message), error->message.length);
        }
        offset += error->header.length;
    }
    jui_engine_outbox_clear(&engine);
}

static void click(void) {
    kit_tick(&engine, engine.clock + jui_shown_us);
    jui_engine_frame(&engine);
    kit_click_at(&engine, (KitPlace){width / 2, middle, engine.clock + jui_shown_us});
    jui_engine_frame(&engine);
}

static void press(void) {
    click();
    taken();
}

static bool line_is(const char *words) {
    const JuiFrame *frame = &engine.frame;
    const JuiDraw *last = &frame->draws[frame->draw_count - 1];
    return engine.notice_height > 0 && last->kind == jui_draw_text && kit_text_is(jui_frame_words(frame, last), words);
}

static void three_full_texts_go_out(ctest_t *test) {
    start(3);
    press();
    CHECK_EQ_U64(test, actions, 1);
    CHECK_EQ_U64(test, errors, 0);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

static void what_is_too_long_to_send_is_told_to_all_three(ctest_t *test) {
    start(fields);
    press();
    CHECK_EQ_U64(test, actions, 0);
    CHECK_EQ_U64(test, errors, 1);
    CHECK(test, strcmp(told, "At most 16384 bytes in an action; it is not sent") == 0);
    CHECK(test, line_is("Not sent: too much text"));
    const JuiA11yRow *row = &engine.frame.a11y_rows.rows[0];
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 1);
    CHECK_EQ_U64(test, row->role, sdk_role_status);
    CHECK_EQ_U64(test, row->flags & sdk_a11y_live_polite, sdk_a11y_live_polite);
    CHECK(test, kit_text_is(jui_frame_text(&engine.frame, row->text_offset, row->text_length), "Not sent: too much text"));
    press();
    CHECK_EQ_U64(test, errors, 0);
    CHECK(test, line_is("Not sent: too much text"));
}

static void a_step_too_many_in_the_queue_is_told_as_that(ctest_t *test) {
    start(1);
    for (uint32_t i = 0; i < fields; i++) {
        click();
    }
    CHECK(test, line_is("Not sent: too many steps waiting"));
    taken();
    CHECK_EQ_U64(test, actions, fields - 1);
    CHECK_EQ_U64(test, errors, 1);
    CHECK(test, strcmp(told, "At most 16384 bytes of waiting actions; the last is not sent") == 0);
    press();
    CHECK(test, actions == 1 && errors == 0);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

static void a_message_of_the_agent_leaves_the_line(ctest_t *test) {
    start(fields);
    press();
    for (uint32_t i = 0; i < fields; i++) {
        kit_text(&engine, slot_word, "text", i % 2 == 0 ? "Send it" : "Send");
        jui_engine_frame(&engine);
        CHECK(test, line_is("Not sent: too much text"));
    }
}

static void the_line_goes_with_the_next_action_that_is_sent(ctest_t *test) {
    start(fields);
    for (uint32_t round = 0; round < fields; round++) {
        kit_data_text(&engine, paths[0], text);
        press();
        CHECK(test, actions == 0 && errors == 1);
        CHECK(test, line_is("Not sent: too much text"));
        kit_data_text(&engine, paths[0], "");
        press();
        CHECK(test, actions == 1 && errors == 0);
        CHECK_EQ_U64(test, engine.notice_height, 0);
    }
}

static void a_lost_act_is_told_on_the_page_that_stands(ctest_t *test) {
    start(0);
    CHECK_EQ_U64(test, kit_act_lost(&engine), jui_apply_ok);
    jui_engine_frame(&engine);
    taken();
    CHECK(test, line_is("The last step may be lost"));
    CHECK(test, errors == 0 && engine.lost_acts == 0);
    press();
    CHECK(test, actions == 1);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

static void a_lost_act_waits_for_the_page_of_the_new_session(ctest_t *test) {
    start(0);
    kit_delete(&engine);
    kit_act_lost(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.notice_height, 0);
    page(0);
    jui_engine_frame(&engine);
    CHECK(test, line_is("The last step may be lost"));
}

static void every_text_of_the_line_is_whole(ctest_t *test) {
    start(0);
    jui_frame_say(&engine, jui_row_none, jui_said_changed);
    jui_engine_frame(&engine);
    CHECK(test, line_is("Not sent: the page has just changed"));
    jui_frame_say(&engine, jui_row_none, jui_said_waiting);
    jui_engine_frame(&engine);
    CHECK(test, line_is("Not sent: too many steps waiting"));
    jui_frame_say(&engine, jui_row_none, jui_said_nothing);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

CTEST_SUITE("unsent",
            {"three_full_texts_go_out", three_full_texts_go_out},
            {"what_is_too_long_to_send_is_told_to_all_three", what_is_too_long_to_send_is_told_to_all_three},
            {"a_step_too_many_in_the_queue_is_told_as_that", a_step_too_many_in_the_queue_is_told_as_that},
            {"a_message_of_the_agent_leaves_the_line", a_message_of_the_agent_leaves_the_line},
            {"the_line_goes_with_the_next_action_that_is_sent", the_line_goes_with_the_next_action_that_is_sent},
            {"a_lost_act_is_told_on_the_page_that_stands", a_lost_act_is_told_on_the_page_that_stands},
            {"a_lost_act_waits_for_the_page_of_the_new_session", a_lost_act_waits_for_the_page_of_the_new_session},
            {"every_text_of_the_line_is_whole", every_text_of_the_line_is_whole})
