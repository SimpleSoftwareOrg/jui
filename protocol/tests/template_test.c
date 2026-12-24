#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define SURFACE_START "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\",\"components\":["
#define TEXT_START SURFACE_START "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\""
#define TEXT_END "\"}}}]}}\n"
#define FORMAT " object:1 call:formatString/1.5 ]"

static void run_template(bool strict, const char *template) {
    ProtocolConfig config = protocol_config_default();
    input_start();
    input_put(TEXT_START);
    input_put(template);
    input_put(TEXT_END);
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input_text(), 0, &capture);
}

static bool described(const char *needle) {
    return strstr(harness_describe(&capture), needle) != NULL;
}

static void templates_compile(ctest_t *test) {
    static const char *const cases[][2] = {
        {"hello world", "[ s:value s:hello world" FORMAT},
        {"value is ${/user/name}", "[ s:value s:value is  path:/user/name concat:2" FORMAT},
        {"${user}", "[ s:value path:user concat:1" FORMAT},
        {"${my-path.with_underscores}", "[ s:value path:my-path.with_underscores concat:1" FORMAT},
        {"a ${x} b ${y} c", "[ s:value s:a  path:x s: b  path:y s: c concat:5" FORMAT},
        {"${x}${y}", "[ s:value path:x path:y concat:2" FORMAT},
        {"${'hello world'}", "[ s:value s:hello world" FORMAT},
        {"${\\\"it's\\\"}", "[ s:value s:it's" FORMAT},
        {"${'it\\\\'s'}", "[ s:value s:it's" FORMAT},
        {"${42}", "[ s:value n:42 concat:1" FORMAT},
        {"${-1.5e2} ${+.5}", "[ s:value n:-150 s:  n:0.5 concat:3" FORMAT},
        {"${true}${false}${null}", "[ s:value true false null concat:3" FORMAT},
        {"${trueish}", "[ s:value path:trueish concat:1" FORMAT},
        {"${now()}", "[ s:value object:0 call:now/1 concat:1" FORMAT},
        {"${formatDate(value:${/d}, format:'yyyy')}", "[ s:value s:value path:/d s:format s:yyyy object:2 call:formatDate/1.8 concat:1" FORMAT},
        {"Row ${@index()}: ${pluralize(value: count, one: 'drop', other: 'drops')}",
         "[ s:value s:Row  n:0 index s::  s:value path:count s:one s:drop s:other s:drops object:3 call:pluralize/1.9 concat:4" FORMAT},
        {"#${@index(offset: 1)}", "[ s:value s:# n:1 index concat:2" FORMAT},
        {"\\\\${x}", "[ s:value s:${ s:x} concat:2" FORMAT},
        {"${}", "[ s:value s:" FORMAT},
        {"${ ${ '' } }", "[ s:value s:" FORMAT},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        run_template(false, cases[i][0]);
        CHECK(test, described(cases[i][1]));
        CHECK_EQ_U64(test, protocol.errors, 0);
    }
}

static void a_function_of_another_catalog_compiles(ctest_t *test) {
    run_template(false, "Due: ${formatMinorUnits(value: ${/due}, currency: 'EUR')}");
    CHECK(test, described("[ s:value s:Due:  s:value path:/due s:currency s:EUR object:2 call:formatMinorUnits/1 concat:2" FORMAT));
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static const char deep_template[] =
    "${${${${${${${${${${${${${${${${${${${${${${${${${"
    "${${${${${${${${${${${${${${${${${${${${${${${${${"
    "${${${${${${${${${${${${${${${${${${${${${${${${${"
    "${${${${${${${${${${${${${${${${${${${${${${${${${"
    "${x"
    "}}}}}}}}}}}}}}}}}}}}}}}}}"
    "}}}}}}}}}}}}}}}}}}}}}}}}}"
    "}}}}}}}}}}}}}}}}}}}}}}}}}"
    "}}}}}}}}}}}}}}}}}}}}}}}}}"
    "}";

static void template_errors(ctest_t *test) {
    static const char *const cases[][2] = {
        {"${a", "VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/text/args/value\",\"message\":\"root (Text): Unclosed interpolation"},
        {"${a b}", "\"message\":\"root (Text): Unexpected characters at end of expression\""},
        {"${f(1)}", "\"message\":\"root (Text): Expected ':' after argument name\""},
        {"${f(: 1)}", "\"message\":\"root (Text): Expected argument name before ':'\""},
        {"${f(a: 1}", "\"message\":\"root (Text): Expected ')' after function arguments\""},
        {"${f(\u00b7a: 1)}", "\"message\":\"root (Text): Expected ':' after argument name\""},
        {"${a\u00bd}", "\"message\":\"root (Text): Unexpected characters at end of expression\""},
        {"${\u0660f()}", "\"message\":\"root (Text): Invalid function name\""},
        {"${1e999}", "\"message\":\"root (Text): Number literal is out of range\""},
        {"${f(a 1)}", "\"message\":\"root (Text): Expected ':' after argument name\""},
        {"${1.2.3}", "\"message\":\"root (Text): Invalid number literal\""},
        {"${1e}", "\"message\":\"root (Text): Invalid number literal\""},
        {"${@shout()}", "VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/text/args/value\","
            "\"message\":\"root (Text): Unknown system function"},
        {"${@index(step: 1)}", "\"message\":\"root (Text): @index only takes an offset\""},
        {"${@1}", "\"message\":\"root (Text): Invalid identifier starting with '@' in expression\""},
        {"${a/b()}", "\"message\":\"root (Text): Invalid function name\""},
        {deep_template, "\"message\":\"root (Text): Max recursion depth reached in parse\""},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        run_template(false, cases[i][0]);
        CHECK(test, capture_has(&capture, cases[i][1]));
        CHECK_EQ_U64(test, protocol.errors, 1);
    }
}

static void template_calls_are_checked(ctest_t *test) {
    run_template(true, "${shout(value: 'a')}");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"root (Text): Unrecognized function\""));
    run_template(false, "${shout(value: 'a')}");
    CHECK(test, described("[ s:value s:value s:a object:1 call:shout/1 concat:1" FORMAT));
    CHECK_EQ_U64(test, protocol.errors, 0);
}

CTEST_SUITE("template",
            {"templates_compile", templates_compile},
            {"a_function_of_another_catalog_compiles", a_function_of_another_catalog_compiles},
            {"template_errors", template_errors},
            {"template_calls_are_checked", template_calls_are_checked})
