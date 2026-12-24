#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"

static void run_default(bool strict, const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void versions_dispatch_by_major(ctest_t *test) {
    static const char *const refused[] = {"1.1", "2.0", "v1.0", "1", "10.0", "0.9", "1.0.0", ""};
    run_default(false, "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "create 0 0 0 's'") != NULL);
    for (uint32_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        input_start();
        input_put("{\"version\":\"");
        input_put(refused[i]);
        input_put("\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n");
        run_default(false, input_text());
        CHECK(test, capture_has(&capture, "{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"\","
                                          "\"message\":\"Unsupported protocol version; send \\\"1.0\\\"\"}"));
        CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
    }
}

static const char extensions_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\","
    "\"metadata\":{\"extensions\":{\"com_example_trace\":{\"id\":1},\"org_other_flags\":[1,2]}}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Text\","
    "\"text\":\"Hi\",\"@metadata\":{\"extensions\":{\"com_example_unknown\":{\"deep\":[true]}}}}]}}\n";

static void unknown_extension_keys_are_ignored(ctest_t *test) {
    run_default(false, extensions_input);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_U64(test, capture.json_used, 0);
    run_default(true, extensions_input);
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void surfaces_close_over_a_gap(ctest_t *test) {
    run_default(false, "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"a\",\"catalogId\":\"" BASIC "\"}}\n"
                       "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"b\",\"catalogId\":\"" BASIC "\"}}\n"
                       "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"c\",\"catalogId\":\"" BASIC "\"}}\n"
                       "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"b\"}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    harness_reset(&capture);
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_drain(&protocol, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "delete 0\ndelete 2\ncommit 4\n");
}

static void unknown_message_keys_in_relaxed_mode(ctest_t *test) {
    static const char input[] = "{\"version\":\"1.0\",\"com_example_hint\":{\"a\":1},\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC
                                "\",\"com_example_x\":[1]}}\n";
    run_default(false, input);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "create 0 0 0 's'") != NULL);
    run_default(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/com_example_hint\",\"message\":\"Unknown message key\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

#define ROOT(text) "\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":" text "}]}}\n"
#define CREATE(name, text) "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"" name "\",\"catalogId\":\"" BASIC "\"," ROOT(text)
#define DATA(name) "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"" name "\",\"path\":\"/a\",\"value\":1}}\n"
#define FAILED(code, name, path) "{\"version\":\"1.0\",\"error\":{\"code\":\"" code "\",\"surfaceId\":\"" name "\",\"path\":\"" path "\",\"message\":\""
#define INACTIVE(name, text) FAILED("INTEGRITY_ERROR", name, "/surfaceId") "Surface is not active" text "\"}}\n"
#define DROPPED(name) INACTIVE(name, ": its createSurface was refused; what follows for it is dropped")
#define NEVER(name) INACTIVE(name, "; send createSurface first")
#define NUMBER_TEXT "root (Text): \\\"text\\\" is a number; a string or {\\\"@path\\\"}\"}}\n"
#define WRONG_TEXT(name) FAILED("VALIDATION_FAILED", name, "/components/0/text") NUMBER_TEXT

static void answered(ctest_t *test, const char *wanted) {
    CHECK_EQ_MEM(test, capture.json, capture.json_used, wanted, strlen(wanted));
}

static void a_refused_surface_is_told_once(ctest_t *test) {
    run_default(false, CREATE("a", "5") DATA("a") DATA("a") DATA("a") CREATE("a", "5") DATA("a") DATA("a") DATA("b") DATA("b"));
    answered(test, WRONG_TEXT("a") DROPPED("a") WRONG_TEXT("a") DROPPED("a") NEVER("b") NEVER("b"));
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
    CHECK_EQ_U64(test, protocol.errors, 9);
}

static void a_surface_that_comes_after_all_is_whole(ctest_t *test) {
    run_default(false, CREATE("a", "5") DATA("a") CREATE("a", "\"x\"") DATA("a"));
    answered(test, WRONG_TEXT("a") DROPPED("a"));
    CHECK(test, strstr(harness_describe(&capture), "create 0 0 0 'a'") != NULL);
    harness_run(&protocol, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"a\"}}\n" DATA("a"), 0, &capture);
    answered(test, WRONG_TEXT("a") DROPPED("a") NEVER("a"));
}

static void a_new_session_forgets_the_refused_surface(ctest_t *test) {
    run_default(false, CREATE("a", "5"));
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_reset(&capture);
    harness_run(&protocol, DATA("a"), 0, &capture);
    answered(test, NEVER("a"));
}

CTEST_SUITE("envelope",
            {"a_refused_surface_is_told_once", a_refused_surface_is_told_once},
            {"a_surface_that_comes_after_all_is_whole", a_surface_that_comes_after_all_is_whole},
            {"a_new_session_forgets_the_refused_surface", a_new_session_forgets_the_refused_surface},
            {"versions_dispatch_by_major", versions_dispatch_by_major},
            {"unknown_extension_keys_are_ignored", unknown_extension_keys_are_ignored}, {"surfaces_close_over_a_gap", surfaces_close_over_a_gap},
            {"unknown_message_keys_in_relaxed_mode", unknown_message_keys_in_relaxed_mode})
