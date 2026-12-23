#include <string.h>

#include "ctest/ctest.h"
#include "core/eval/eval.h"

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[8192];
static uint32_t program_length;
static uint64_t outbox[1024];
static uint64_t inbox[256];
static RecordsWriter sender;
static JuiRouting routing;
static JuiRouting other;
static JuiRoute route = {0, 0, 0, false, true, false, NULL, jui_route_all_remote, NULL, &routing};

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void reset_all(void) {
    jui_eval_route_reset(&routing);
    route.routing = &routing;
    jui_data_init(&data);
    jui_data_open(&data, 0);
    route.scope = 0;
    route.activated = false;
    route.listener = true;
    records_writer_open(&sender, (uint8_t *)outbox, sizeof outbox, 1);
}

static void put_text(const char *path, const char *text) {
    JuiScalar scalar = {jui_kind_string, false, {0, 0}, {(const uint8_t *)text, (uint32_t)strlen(text)}};
    JuiBytes where = {(const uint8_t *)path, (uint32_t)strlen(path)};
    jui_data_put(&data, 0, where, &scalar);
}

static void ask(const char *function, const char *key, const char *value) {
    if (key != NULL) {
        text_op(records_op_string, key);
        text_op(records_op_string, value);
    }
    records_program_emit(&writer, records_op_object, key != NULL ? 1 : 0, 0);
    text_op(records_op_call, function);
    records_program_resolve(&writer, 0, RECORDS_NONE);
}

static void finish(void) {
    program_length = records_program_finish(&writer, program, sizeof program);
}

static void single(const char *function, const char *key, const char *value) {
    records_program_reset(&writer);
    ask(function, key, value);
    finish();
}

static JuiRouted run(JuiValue *result) {
    JuiExprInput input = {{program, program_length}, &data, jui_data_root(&data, 0), jui_expr_no_item};
    return jui_eval_route(&expr, input, &route, result);
}

static uint32_t sent(void) {
    records_writer_open(&sender, (uint8_t *)outbox, sizeof outbox, 1);
    return jui_eval_route_send(route.routing, &sender, 0);
}

static const RecordsAgentCall *sent_call(uint32_t index) {
    uint32_t place = 0;
    for (uint32_t i = 0; place < sender.used; i++) {
        const RecordsAgentCall *call = (const RecordsAgentCall *)(const void *)((const uint8_t *)outbox + place);
        if (i == index) {
            return call;
        }
        place += call->header.length;
    }
    return NULL;
}

static uint64_t kept[128];

static const RecordsAgentCall *keep(uint32_t index) {
    const RecordsAgentCall *call = sent_call(index);
    memcpy(kept, call, call->header.length);
    return (const RecordsAgentCall *)(const void *)kept;
}

static RecordsProgramWriter answer;

static void settle_text(const RecordsAgentCall *call, uint32_t code, const char *value) {
    static uint8_t bytes[512];
    records_program_reset(&answer);
    records_program_text(&answer, records_op_string, (const uint8_t *)value, (uint32_t)strlen(value));
    uint32_t length = records_program_finish(&answer, bytes, sizeof bytes);
    RecordsWriter writer_in;
    records_writer_open(&writer_in, (uint8_t *)inbox, sizeof inbox, 1);
    RecordsFunctionResult *result = records_writer_start(&writer_in, records_kind_function_result, 0);
    result->code = code;
    result->call_id = records_writer_tail(&writer_in, records_span_bytes(&call->header, call->call_id), call->call_id.length);
    result->value = records_writer_tail(&writer_in, bytes, code == 0 ? length : 0);
    result->message = records_writer_tail(&writer_in, value, code == 0 ? 0 : (uint32_t)strlen(value));
    records_writer_finish(&writer_in);
    jui_eval_route_settle(route.routing, (const RecordsFunctionResult *)inbox);
}

static int text_is(JuiValue value, const char *expected) {
    return value.type == jui_type_string && value.text.length == strlen(expected) &&
           memcmp(value.text.bytes, expected, value.text.length) == 0;
}

static void undeclared_calls_wait_for_the_agent(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("fetchRate", "base", "EUR");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, result.type, jui_type_null);
    CHECK_EQ_U64(test, sent(), 1);
    const RecordsAgentCall *call = keep(0);
    CHECK_EQ_U64(test, call->flags, 0);
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, sent(), 0);
    settle_text(call, 0, "1.08");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_value);
    CHECK(test, text_is(result, "1.08"));
    CHECK_EQ_U64(test, sent(), 0);
}

static void argument_order_is_canonical(ctest_t *test) {
    JuiValue result;
    reset_all();
    records_program_reset(&writer);
    text_op(records_op_string, "a");
    text_op(records_op_string, "1");
    text_op(records_op_string, "b");
    text_op(records_op_string, "2");
    records_program_emit(&writer, records_op_object, 2, 0);
    text_op(records_op_call, "cross");
    finish();
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    records_program_reset(&writer);
    text_op(records_op_string, "b");
    text_op(records_op_string, "2");
    text_op(records_op_string, "a");
    text_op(records_op_string, "1");
    records_program_emit(&writer, records_op_object, 2, 0);
    text_op(records_op_call, "cross");
    finish();
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, sent(), 0);
}

static void failures_are_reported_once_and_kept(ctest_t *test) {
    JuiValue result;
    JuiRouteError error;
    reset_all();
    records_program_reset(&writer);
    text_op(records_op_string, "value");
    ask("fetchGreeting", NULL, NULL);
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "formatString");
    finish();
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, sent(), 1);
    settle_text(sent_call(0), records_code_expression_error, "offline");
    CHECK(test, jui_eval_route_error(&routing, &error));
    CHECK_EQ_U64(test, error.code, records_code_expression_error);
    CHECK_EQ_MEM(test, error.message, error.message_length, "offline", 7);
    CHECK(test, !jui_eval_route_error(&routing, &error));
    CHECK_EQ_U64(test, run(&result).state, jui_routed_quiet);
    CHECK_EQ_U64(test, sent(), 0);
    route.fresh = true;
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    route.fresh = false;
    CHECK_EQ_U64(test, sent(), 1);
}

static void cancelled_calls_wait_until_the_model_changes(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("fetchRate", NULL, NULL);
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    jui_eval_route_cancel(&routing, 0);
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, sent(), 0);
    jui_eval_route_touch(&routing, 0);
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    jui_eval_route_forget(&routing, 0);
    CHECK_EQ_U64(test, sent(), 0);
}

static void actions_never_share(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("submit", "id", "o-1");
    route.activated = true;
    route.scope = jui_eval_route_scope(&routing);
    run(&result);
    CHECK(test, jui_eval_route_open(&routing, route.scope));
    uint32_t first = route.scope;
    route.scope = jui_eval_route_scope(&routing);
    run(&result);
    CHECK_EQ_U64(test, sent(), 2);
    CHECK_EQ_U64(test, sent_call(0)->flags, records_agent_activated);
    jui_eval_route_release(&routing, first);
    CHECK(test, !jui_eval_route_open(&routing, first));
    CHECK(test, jui_eval_route_open(&routing, route.scope));
}

static void local_paths_feed_agent_arguments(ctest_t *test) {
    JuiValue result;
    reset_all();
    put_text("/base", "EUR");
    records_program_reset(&writer);
    text_op(records_op_string, "base");
    text_op(records_op_path, "/base");
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "fetchRate");
    finish();
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    put_text("/base", "USD");
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
}

static void some_calls_never_route(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("@later", NULL, NULL);
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    route.listener = false;
    single("fetchRate", NULL, NULL);
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    route.listener = true;
    records_program_reset(&writer);
    text_op(records_op_string, "Rate: ");
    ask("fetchRate", NULL, NULL);
    records_program_emit(&writer, records_op_concat, 2, 0);
    finish();
    JuiRouted routed = run(&result);
    CHECK_EQ_U64(test, routed.state, jui_routed_value);
    CHECK(test, routed.noted);
    CHECK(test, text_is(result, "Rate: "));
    CHECK_EQ_U64(test, sent(), 0);
}

static void renderer_calls_are_answered(ctest_t *test) {
    reset_all();
    single("formatString", "value", "hi");
    RecordsWriter writer_in;
    records_writer_open(&writer_in, (uint8_t *)inbox, sizeof inbox, 1);
    RecordsFunctionCall *call = records_writer_start(&writer_in, records_kind_function_call, 0);
    call->surface = 0;
    call->call_id = records_writer_tail(&writer_in, "c1", 2);
    call->program = records_writer_tail(&writer_in, program, program_length);
    records_writer_finish(&writer_in);
    records_writer_open(&sender, (uint8_t *)outbox, sizeof outbox, 1);
    CHECK_EQ_U64(test, jui_eval_rpc(&expr, &data, (const RecordsFunctionCall *)inbox, &sender), 1);
    const RecordsFunctionResult *result = (const RecordsFunctionResult *)outbox;
    CHECK_EQ_U64(test, result->header.kind, records_kind_function_result);
    CHECK_EQ_U64(test, result->code, 0);
    CHECK(test, records_program_check(records_span_bytes(&result->header, result->value), result->value.length, true));
    single("unknownThing", NULL, NULL);
    records_writer_open(&writer_in, (uint8_t *)inbox, sizeof inbox, 1);
    call = records_writer_start(&writer_in, records_kind_function_call, 0);
    call->surface = RECORDS_NONE;
    call->call_id = records_writer_tail(&writer_in, "c2", 2);
    call->program = records_writer_tail(&writer_in, program, program_length);
    records_writer_finish(&writer_in);
    records_writer_open(&sender, (uint8_t *)outbox, sizeof outbox, 1);
    CHECK_EQ_U64(test, jui_eval_rpc(&expr, &data, (const RecordsFunctionCall *)inbox, &sender), 1);
    CHECK_EQ_U64(test, result->code, records_code_invalid_function_call);
}

static void open_url_needs_activation(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("openUrl", "url", "https://example.com");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    route.activated = true;
    CHECK_EQ_U64(test, run(&result).state, jui_routed_value);
    CHECK_EQ_U64(test, sent(), 0);
}

static bool refused_with(const char *wanted) {
    JuiRouteError error;
    if (!jui_eval_route_error(&routing, &error)) {
        return false;
    }
    return wanted == NULL ? error.message_length > 0
                          : error.message_length == strlen(wanted) && memcmp(error.message, wanted, error.message_length) == 0;
}

static void open_url_keeps_the_https_url_and_refuses_other_schemes(ctest_t *test) {
    JuiValue result;
    JuiBytes url = {0, 0};
    reset_all();
    route.activated = true;
    routing.collect_open = true;
    single("openUrl", "url", "https://example.com/pull/614");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_value);
    CHECK(test, jui_eval_route_take_open(&routing, &url));
    const char *wanted = "https://example.com/pull/614";
    CHECK(test, url.length == strlen(wanted) && memcmp(url.bytes, wanted, url.length) == 0);
    single("openUrl", "url", "http://example.com/plain");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    CHECK(test, refused_with("Unsupported URL scheme: http"));
    CHECK_EQ_U64(test, sent(), 0);
}

static void open_url_without_activation_is_refused_only_in_an_action(ctest_t *test) {
    JuiValue result;
    reset_all();
    single("openUrl", "url", "https://example.com");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    CHECK(test, !refused_with(NULL));
    reset_all();
    route.activated = true;
    routing.collect_open = true;
    single("openUrl", "url", "mailto:a@example.com");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_failed);
    CHECK(test, refused_with(NULL));
}

static bool opens(const char *text, uint32_t length) {
    JuiValue result;
    JuiBytes url = {0, 0};
    reset_all();
    route.activated = true;
    routing.collect_open = true;
    static char copy[4096];
    memcpy(copy, text, length);
    copy[length] = 0;
    single("openUrl", "url", copy);
    bool routed = run(&result).state == jui_routed_value;
    bool taken = jui_eval_route_take_open(&routing, &url);
    bool refused = refused_with(NULL);
    return routed && taken && !refused;
}

static void open_url_refuses_what_it_would_have_to_mend(ctest_t *test) {
    static const char *const refused[] = {
        "",
        "https://exa<mple.example/",
        "https://good.example:99999/",
        "https://good.example:65536/",
        "https://good.example:x/",
        "https://good.example:443:1/",
        "https://good.example:/",
        "https://%65vil.example/",
        "https://[::1]/",
        "https://example.org./",
        "https://a..example/",
        "https://-a.example/",
        "https://a-.example/",
        "https://a_b.example/",
        "https://127.1/",
        "https://0x7f.1/",
        "https://1.2.3.04/",
        "https://256.1.1.1/",
        "https://a.1/",
        "https://example.org/\xf3\xa0\x81\xbf",
        " https://example.org",
        "\nhttps://example.org",
        "https://example.org/a\r\nb",
        "https://example.org/a b",
        "https://example.org/\xff",
        "https://example.org/\xc0\xaf",
        "https://example.org/\xe2\x80\xae",
        "https://example.org/\xc2\xa0",
        "https://good.example@evil.example/",
        "https://ex\xc3\xa4mple.org/",
        "https:evil.example",
        "https:/admin",
        "https:\\\\evil.example",
        "https://",
        "https:",
        "https:///path",
        "https://:443/",
        "http://example.org",
    };
    static const char *const allowed[] = {"https://example.org", "HTTPS://Example.ORG:8443/a?b=1#c", "https://example.org/caf\xc3\xa9",
        "https://127.0.0.1:65535/", "https://a-b.example#f", "https://xn--nxasmq6b.example?q", "https://1.example/"};
    for (uint32_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        CHECK(test, !opens(refused[i], (uint32_t)strlen(refused[i])));
    }
    for (uint32_t i = 0; i < sizeof allowed / sizeof allowed[0]; i++) {
        CHECK(test, opens(allowed[i], (uint32_t)strlen(allowed[i])));
    }
}

static void open_url_stops_at_two_thousand_and_forty_eight_bytes(ctest_t *test) {
    static char url[4096];
    static const char start[] = "https://example.org/";
    memset(url, 'a', sizeof url);
    memcpy(url, start, sizeof start - 1);
    CHECK(test, opens(url, jui_route_open_bytes));
    CHECK(test, !opens(url, jui_route_open_bytes + 1));
}

static int first_call_is(const char *ident) {
    const RecordsAgentCall *call = sent_call(0);
    JuiBytes found = {records_span_bytes(&call->header, call->call_id), call->call_id.length};
    return found.length == strlen(ident) && memcmp(found.bytes, ident, found.length) == 0;
}

static void each_routing_keeps_its_own_calls(ctest_t *test) {
    JuiValue result;
    reset_all();
    jui_eval_route_reset(&other);
    single("fetchRate", "base", "EUR");
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    const RecordsAgentCall *call = keep(0);
    route.routing = &other;
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    CHECK_EQ_U64(test, sent(), 1);
    CHECK(test, first_call_is("r1"));
    route.routing = &routing;
    settle_text(call, 0, "1.08");
    CHECK_EQ_U64(test, run(&result).state, jui_routed_value);
    route.routing = &other;
    CHECK_EQ_U64(test, run(&result).state, jui_routed_waiting);
    route.routing = &routing;
}

static void reset_starts_serials_and_scopes_at_one(ctest_t *test) {
    JuiValue result;
    reset_all();
    CHECK_EQ_U64(test, jui_eval_route_scope(&routing), 1);
    CHECK_EQ_U64(test, jui_eval_route_scope(&routing), 2);
    single("fetchRate", NULL, NULL);
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    CHECK(test, first_call_is("r1"));
    jui_eval_route_reset(&routing);
    CHECK_EQ_U64(test, jui_eval_route_scope(&routing), 1);
    run(&result);
    CHECK_EQ_U64(test, sent(), 1);
    CHECK(test, first_call_is("r1"));
}

static void a_damaged_book_is_not_valid(ctest_t *test) {
    reset_all();
    CHECK(test, jui_eval_route_valid(&routing));
    routing.book.entries[1].state = UINT32_MAX;
    CHECK(test, !jui_eval_route_valid(&routing));
    reset_all();
    routing.book.entries[0].program_length = jui_route_program_bytes + 1;
    CHECK(test, !jui_eval_route_valid(&routing));
    reset_all();
    routing.book.error_used = 1;
    routing.book.errors[0].message_length = jui_route_message_bytes + 1;
    CHECK(test, !jui_eval_route_valid(&routing));
    reset_all();
    routing.book.serial_next = 0;
    CHECK(test, !jui_eval_route_valid(&routing));
}

static void queued_errors_are_checked_for_size(ctest_t *test) {
    reset_all();
    routing.book.error_used = 1;
    routing.book.errors[0].ident_length = jui_route_id_bytes;
    routing.book.errors[0].message_length = jui_route_message_bytes;
    CHECK(test, jui_eval_route_valid(&routing));
    routing.book.errors[0].ident_length = jui_route_id_bytes + 1;
    CHECK(test, !jui_eval_route_valid(&routing));
}

CTEST_SUITE("route",
            {"undeclared_calls_wait_for_the_agent", undeclared_calls_wait_for_the_agent},
            {"argument_order_is_canonical", argument_order_is_canonical},
            {"failures_are_reported_once_and_kept", failures_are_reported_once_and_kept},
            {"cancelled_calls_wait_until_the_model_changes", cancelled_calls_wait_until_the_model_changes},
            {"actions_never_share", actions_never_share},
            {"local_paths_feed_agent_arguments", local_paths_feed_agent_arguments},
            {"some_calls_never_route", some_calls_never_route},
            {"renderer_calls_are_answered", renderer_calls_are_answered},
            {"open_url_needs_activation", open_url_needs_activation},
            {"open_url_refuses_what_it_would_have_to_mend", open_url_refuses_what_it_would_have_to_mend},
            {"open_url_stops_at_two_thousand_and_forty_eight_bytes", open_url_stops_at_two_thousand_and_forty_eight_bytes},
            {"open_url_keeps_the_https_url_and_refuses_other_schemes", open_url_keeps_the_https_url_and_refuses_other_schemes},
            {"open_url_without_activation_is_refused_only_in_an_action", open_url_without_activation_is_refused_only_in_an_action},
            {"each_routing_keeps_its_own_calls", each_routing_keeps_its_own_calls},
            {"reset_starts_serials_and_scopes_at_one", reset_starts_serials_and_scopes_at_one},
            {"a_damaged_book_is_not_valid", a_damaged_book_is_not_valid},
            {"queued_errors_are_checked_for_size", queued_errors_are_checked_for_size})
