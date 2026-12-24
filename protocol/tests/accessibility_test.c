#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define SURFACE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\",\"components\":["
#define UPDATE "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["

static void run_default(bool strict, const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void refused_with(ctest_t *test, const char *component, const char *error) {
    input_start();
    input_put(SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",");
    input_put(component);
    input_put("}]}}\n");
    run_default(false, input_text());
    CHECK(test, capture_has(&capture, error));
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
}

static void attributes_become_reserved_properties(ctest_t *test) {
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"label\":\"Mute\","
                              "\"description\":\"Silences it\",\"live\":\"polite\",\"hidden\":false}}]}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_STR(test, harness_describe(&capture),
                 "hello\ncatalog 0 18 '" BASIC "'\ncreate 0 0 0 's' '" BASIC "'\ncomponent 0 0 0 0 5 'root' 'Text'\n"
                 "property 0 0 'text'#0 'Hi'\nproperty 0 0 '@accessibility/label'#248 'Mute'\n"
                 "property 0 0 '@accessibility/description'#249 'Silences it'\nproperty 0 0 '@accessibility/live'#250 1\n"
                 "property 0 0 '@accessibility/hidden'#251 false\ncommit 0\n");
}

static void dynamic_attributes_are_programs(ctest_t *test) {
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"label\":{\"@path\":\"/name\"},"
                              "\"description\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Hi ${/name}\"}},"
                              "\"hidden\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/shown\"}}}}}]}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "property 0 0 '@accessibility/label'#248 [ path:/name ]\n") != NULL);
    CHECK(test, strstr(harness_describe(&capture),
                       "property 0 0 '@accessibility/description'#249 [ s:value s:Hi  path:/name concat:2 object:1 call:formatString/1.") != NULL);
    CHECK(test, strstr(harness_describe(&capture), "property 0 0 '@accessibility/hidden'#251 [ s:value path:/shown object:1 call:not/1.") != NULL);
    CHECK(test, strstr(harness_describe(&capture), "component 0 0 0 0 4 'root' 'Text'\n") != NULL);
}

static void an_update_replaces_the_attributes(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"label\":\"One\",\"live\":\"assertive\"}}]}}\n"
                       UPDATE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"hidden\":true}}]}}\n"
                       UPDATE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\"}]}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture),
                       "component 0 0 0 0 3 'root' 'Text'\nproperty 0 0 'text'#0 'Hi'\nproperty 0 0 '@accessibility/label'#248 'One'\n"
                       "property 0 0 '@accessibility/live'#250 2\ncommit 0\n") != NULL);
    CHECK(test, strstr(harness_describe(&capture),
                       "component 0 0 0 0 2 'root' 'Text'\nproperty 0 0 'text'#0 'Hi'\nproperty 0 0 '@accessibility/hidden'#251 true\ncommit 1\n") != NULL);
    CHECK(test, strstr(harness_describe(&capture), "component 0 0 0 0 1 'root' 'Text'\nproperty 0 0 'text'#0 'Hi'\ncommit 2\n") != NULL);
}

static void the_legacy_bare_key_is_carried_too(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"accessibility\":{\"label\":\"Legacy\"}}]}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "property 0 0 '@accessibility/label'#248 'Legacy'\n") != NULL);
    refused_with(test, "\"@accessibility\":{\"label\":\"New\"},\"accessibility\":{\"label\":\"Old\"}",
                 "\"path\":\"/components/0/accessibility\",\"message\":\"root (Text): Duplicate component property\"");
    refused_with(test, "\"@accessibility\":{},\"accessibility\":{}", "\"path\":\"/components/0/accessibility\","
            "\"message\":\"root (Text): Duplicate component property\"");
}

static void attributes_are_validated(ctest_t *test) {
    refused_with(test, "\"@accessibility\":\"Mute\"", "\"path\":\"/components/0/@accessibility\","
            "\"message\":\"root (Text): @accessibility must be an object\"");
    refused_with(test, "\"@accessibility\":{\"role\":\"button\"}",
                 "\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/@accessibility/role\","
                 "\"message\":\"root (Text): Unknown accessibility attribute\"");
    refused_with(test, "\"@accessibility\":{\"live\":\"rude\"}",
                 "\"path\":\"/components/0/@accessibility/live\",\"message\":\"root (Text): live must be off, polite or assertive\"");
    refused_with(test, "\"@accessibility\":{\"live\":{\"@path\":\"/live\"}}", "\"path\":\"/components/0/@accessibility/live\"");
    refused_with(test, "\"@accessibility\":{\"label\":7}",
                 "\"path\":\"/components/0/@accessibility/label\",\"message\":\"root (Text): Accessibility attribute must be a string, a binding or a call\"");
    refused_with(test, "\"@accessibility\":{\"description\":[\"a\"]}", "\"path\":\"/components/0/@accessibility/description\"");
    refused_with(test, "\"@accessibility\":{\"label\":{\"text\":\"a\"}}", "\"path\":\"/components/0/@accessibility/label\"");
    refused_with(test, "\"@accessibility\":{\"hidden\":\"yes\"}",
                 "\"path\":\"/components/0/@accessibility/hidden\","
            "\"message\":\"root (Text): Accessibility attribute must be a boolean, a binding or a call\"");
    refused_with(test, "\"@accessibility\":{\"hidden\":null}", "\"path\":\"/components/0/@accessibility/hidden\"");
    refused_with(test, "\"@accessibility\":{\"label\":\"a\",\"label\":\"b\"}",
                 "\"path\":\"/components/0/@accessibility/label\",\"message\":\"root (Text): Duplicate accessibility attribute\"");
    refused_with(test, "\"@accessibility\":{\"label\":{\"@path\":3}}", "\"message\":\"root (Text): @path must be a string\"");
}

static void calls_in_attributes_are_checked(ctest_t *test) {
    refused_with(test, "\"@accessibility\":{\"label\":{\"@call\":\"formatString\",\"args\":{}}}",
                 "\"message\":\"root (Text): Function call is missing a required argument\"");
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"label\":{\"@call\":\"nope\"}}}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/@accessibility/label\",\"message\":\"root (Text): Unrecognized function\""));
}

CTEST_SUITE("accessibility",
            {"attributes_become_reserved_properties", attributes_become_reserved_properties},
            {"dynamic_attributes_are_programs", dynamic_attributes_are_programs},
            {"an_update_replaces_the_attributes", an_update_replaces_the_attributes},
            {"the_legacy_bare_key_is_carried_too", the_legacy_bare_key_is_carried_too},
            {"attributes_are_validated", attributes_are_validated},
            {"calls_in_attributes_are_checked", calls_in_attributes_are_checked})
