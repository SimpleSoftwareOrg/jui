#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "protocol/protocol.h"
#include "records/records.h"

static Protocol protocol;
static Capture capture;
static uint64_t asked[16];

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n"
#define PARTS(list) "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[" list "]}}\n"
#define TEXT(name) "{\"id\":\"" name "\",\"component\":\"Text\",\"text\":\"Go\"}"
#define HOLDS(name, type, list) "{\"id\":\"" name "\",\"component\":\"" type "\",\"children\":[" list "]}"
#define WEIGHTED "{\"id\":\"wide\",\"component\":\"Text\",\"text\":\"Go\",\"weight\":1}"
#define SAID(text) "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"s\",\"message\":\"" text "\"}}\n"

static void begin(void) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
}

static const char *said(const char *input) {
    harness_run(&protocol, input, 0, &capture);
    harness_reset(&capture);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)asked, sizeof asked, 1);
    RecordsError *record = records_writer_start(&writer, records_kind_error, 0);
    record->code = records_code_look;
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    uint32_t length = records_writer_finish(&writer);
    if (protocol_receive(&protocol, (const uint8_t *)asked, length) != length || protocol.refused != 0) {
        return "refused";
    }
    harness_drain(&protocol, &capture);
    capture.json[capture.json_used] = 0;
    return (const char *)capture.json;
}

static void what_has_not_come_is_said_once(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE), SAID("s: child \\\"root\\\" has not come so far"));
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "Column", "\"price\",\"name\""))),
                 SAID("root: child \\\"price\\\" has not come so far") SAID("root: child \\\"name\\\" has not come so far"));
    CHECK_EQ_STR(test, said(PARTS(TEXT("price"))), "");
    CHECK_EQ_STR(test, said(PARTS(TEXT("name"))), "");
}

static void a_surface_created_anew_is_told_again(ctest_t *test) {
    static const char line[] = SAID("root: child \\\"price\\\" has not come so far");
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("root", "Column", "\"price\""))), line);
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "Column", "\"price\""))), "");
    CHECK_EQ_STR(test, said("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n"), "");
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("root", "Column", "\"price\""))), line);
}

static void a_component_that_nobody_names_is_not_told(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("root", "Column", "\"old\"") "," TEXT("old") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "Column", "\"wide\""))), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "Column", "\"old\""))), "");
}

static void a_weight_counts_in_a_row_or_a_column(ctest_t *test) {
    static const char line[] = SAID("root: child \\\"wide\\\" has a weight, which counts only directly in a Row or Column");
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("root", "List", "\"wide\"") "," WEIGHTED)), line);
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "List", "\"wide\"") "," WEIGHTED)), "");
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("root", "Row", "\"wide\"") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "Column", "\"wide\"") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("root", "List", "\"wide\"") "," TEXT("wide"))), "");
}

static void eight_are_said_and_the_rest_at_the_next_look(ctest_t *test) {
    begin();
    const char *all = said(CREATE PARTS(HOLDS("root", "Column", "\"a\",\"b\",\"c\",\"d\",\"e\",\"f\",\"g\",\"h\",\"i\",\"j\"")));
    CHECK(test, strstr(all, "child \\\"h\\\" has not come so far\"") != NULL);
    CHECK(test, strstr(all, "child \\\"i\\\"") == NULL);
    CHECK_EQ_STR(test, said(""), SAID("root: child \\\"i\\\" has not come so far") SAID("root: child \\\"j\\\" has not come so far"));
}

CTEST_SUITE("look",
            {"what_has_not_come_is_said_once", what_has_not_come_is_said_once},
            {"a_surface_created_anew_is_told_again", a_surface_created_anew_is_told_again},
            {"a_component_that_nobody_names_is_not_told", a_component_that_nobody_names_is_not_told},
            {"a_weight_counts_in_a_row_or_a_column", a_weight_counts_in_a_row_or_a_column},
            {"eight_are_said_and_the_rest_at_the_next_look", eight_are_said_and_the_rest_at_the_next_look})
