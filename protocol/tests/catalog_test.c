#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static void run_default(bool strict, const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static bool described(const char *needle) {
    return strstr(harness_describe(&capture), needle) != NULL;
}

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define SURFACE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\",\"components\":["

static void basic_is_registered_by_default(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    CHECK(test, !config.strict);
    CHECK_EQ_U64(test, config.catalog_count, 1);
    CHECK_EQ_STR(test, config.catalogs[0]->catalog_id, BASIC);
    CHECK_EQ_STR(test, config.catalogs[0]->version, "1.0");
    CHECK_EQ_U64(test, config.catalogs[0]->type_count, 18);
    CHECK_EQ_U64(test, config.catalogs[0]->function_count, 14);
}

static void properties_get_their_slots(ctest_t *test) {
    run_default(false,
                SURFACE "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"t\",\"content\":\"c\"},"
                        "{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Hi\",\"variant\":\"body\",\"extra\":1},"
                        "{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"t\"]}]}}\n");
    CHECK_EQ_STR(test, harness_describe(&capture),
                 "hello\ncatalog 0 18 '" BASIC "'\ncreate 0 0 0 's' '" BASIC "'\ncomponent 0 0 0 10 0 'root' 'Modal'\n"
                 "children 0 0 'trigger'#0 list 1\nchildren 0 0 'content'#1 list 2\ncomponent 0 1 0 0 3 't' 'Text'\n"
                 "property 0 1 'text'#0 'Hi'\nproperty 0 1 'variant'#1 'body'\nproperty 0 1 'extra' 1\n"
                 "component 0 2 0 6 0 'c' 'Column'\nchildren 0 2 'children'#0 list 1\ncommit 0\n");
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void schemas_are_checked(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"variant\":\"huge\"}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"root\"}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@checks\":[]}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Gauge\"}]}}\n";
    run_default(false, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/variant\",\"message\":\"Property value does not match its schema\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/action\",\"message\":\"Component is missing a required property\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/@checks\",\"message\":\"Component type is not checkable\""));
    CHECK(test, capture_has(&capture, "\"message\":\"Unknown component type for the catalog\""));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void strict_mode_closes_schemas(ctest_t *test) {
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/extra\",\"message\":\"Unknown property for the component type\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void calls_resolve_functions(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":3}}}]}}\n");
    CHECK(test, described("property 0 0 'text'#0 [ s:value n:3 object:1 call:formatNumber/1.6 ]"));
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void calls_are_checked(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":true}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"@shout\",\"args\":{}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"f\",\"catalogId\":\"elsewhere\",\"args\":{}}}]}}\n";
    run_default(false, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"Argument does not match the function's schema\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"Function call is missing a required argument\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"Unknown system function\""));
    CHECK(test, capture_has(&capture, "\"CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/components/0/text\""));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void unknown_functions_in_strict_mode(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"shout\",\"args\":{}}}]}}\n";
    run_default(false, input);
    CHECK(test, described("property 0 0 'text'#0 [ object:0 call:shout/1 ]"));
    CHECK_EQ_U64(test, protocol.errors, 0);
    run_default(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"Unrecognized function\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void legacy_envelope_keys(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\","
                                        "\"metadata\":{\"extensions\":{\"com_example_x\":1}},\"catalogId\":\"" BASIC "\"}]}}\n" SURFACE
                                        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\","
                                        "\"metadata\":{\"extensions\":{\"com.example\":1}}}]}}\n" SURFACE
                                        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"metadata\":{\"other\":1}}]}}\n";
    run_default(true, input);
    CHECK(test, described("property 0 0 '@metadata' [ s:extensions s:com_example_x n:1 object:1 object:1 ]"));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/metadata\",\"message\":\"Extension key must be a UAX #31 identifier\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/metadata\",\"message\":\"metadata only holds an extensions object\""));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

static void templates_need_a_path(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"componentId\":\"row\"}},"
                               "{\"id\":\"row\",\"component\":\"Text\",\"text\":\"Hi\"}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/children\",\"message\":\"Property value does not match its schema\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

CTEST_SUITE("catalog",
            {"basic_is_registered_by_default", basic_is_registered_by_default},
            {"properties_get_their_slots", properties_get_their_slots},
            {"schemas_are_checked", schemas_are_checked},
            {"strict_mode_closes_schemas", strict_mode_closes_schemas},
            {"calls_resolve_functions", calls_resolve_functions},
            {"calls_are_checked", calls_are_checked},
            {"unknown_functions_in_strict_mode", unknown_functions_in_strict_mode},
            {"legacy_envelope_keys", legacy_envelope_keys},
            {"templates_need_a_path", templates_need_a_path})
