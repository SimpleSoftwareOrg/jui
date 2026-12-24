#include "ctest/ctest.h"
#include "harness.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n"
#define PARTS(list) "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[" list "]}}\n"
#define TEXT(name) "{\"id\":\"" name "\",\"component\":\"Text\",\"text\":\"Go\"}"
#define HOLDS(type) "{\"id\":\"root\",\"component\":\"" type "\",\"children\":[\"wide\"]}"
#define WEIGHTED "{\"id\":\"wide\",\"component\":\"Text\",\"text\":\"Go\",\"weight\":1}"
#define ERROR(place, text) "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/" place "\",\"message\":\"" text "\"}}\n"
#define SAID(place) ERROR(place "weight", "wide: \\\"weight\\\" counts only directly in a Row or Column")

static void begin(void) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
}

static const char *said(const char *input) {
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
    capture.json[capture.json_used] = 0;
    return protocol.refused == 0 ? (const char *)capture.json : "refused";
}

static void it_counts_in_a_row_or_a_column(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("Row") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("Column"))), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("List") "," TEXT("wide"))), "");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void elsewhere_it_is_told_and_the_page_is_taken(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("List") "," WEIGHTED)), SAID("1/"));
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, protocol.surfaces.active[0], 1);
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("Row") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("List"))), SAID("wide/"));
}

static void it_is_told_once_until_a_surface_is_created(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("List") "," WEIGHTED)), SAID("1/"));
    CHECK_EQ_STR(test, said(PARTS(HOLDS("List") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n"), "");
    CHECK_EQ_STR(test, said(CREATE PARTS(HOLDS("List") "," WEIGHTED)), SAID("1/"));
}

static void a_component_that_is_not_on_the_page_is_not_judged(ctest_t *test) {
    begin();
    CHECK_EQ_STR(test, said(CREATE PARTS(TEXT("root") "," WEIGHTED)), "");
    CHECK_EQ_STR(test, said(PARTS(HOLDS("Row"))), "");
    CHECK_EQ_STR(test, said(PARTS(TEXT("root"))), "");
}

CTEST_SUITE("weight",
            {"it_counts_in_a_row_or_a_column", it_counts_in_a_row_or_a_column},
            {"elsewhere_it_is_told_and_the_page_is_taken", elsewhere_it_is_told_and_the_page_is_taken},
            {"it_is_told_once_until_a_surface_is_created", it_is_told_once_until_a_surface_is_created},
            {"a_component_that_is_not_on_the_page_is_not_judged", a_component_that_is_not_on_the_page_is_not_judged})
