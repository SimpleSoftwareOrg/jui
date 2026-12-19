#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/catalogs/known.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static void run_known(bool strict, const char *input) {
    harness_open(&protocol, strict, protocol_catalog_known, protocol_catalog_known_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static bool described(const char *needle) {
    return strstr(harness_describe(&capture), needle) != NULL;
}

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define NAV "io.github.simplesoftwareorg.jui.nav.v1"
#define OVERLAY "io.github.simplesoftwareorg.jui.overlay.v1"
#define TABLE "io.github.simplesoftwareorg.jui.table.v1"
#define SURFACE(catalog) "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" catalog "\",\"components\":["
#define END "]}}\n"
#define TEXT(ident) "{\"id\":\"" ident "\",\"component\":\"Text\",\"@catalogId\":\"" BASIC "\",\"text\":\"x\"}"
#define REFUSED(code, path, message) "\"" code "\",\"surfaceId\":\"s\",\"path\":\"/components/0" path "\",\"message\":\"" message "\""
#define MISMATCH "Property value does not match its schema"
#define MISSING "Component is missing a required property"
#define ARGS "/action/functionCall/args"
#define ABSENT_ARGUMENT "Function call is missing a required argument"
#define WRONG_ARGUMENT "Argument does not match the function's schema"
#define UNKNOWN REFUSED("VALIDATION_FAILED", "/component", "Unknown component type for the catalog")

static const char nav_surface[] =
    SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavHost\",\"route\":{\"@path\":\"/nav/route\"},\"routes\":[\"home\",\"form\"],"
                 "\"stack\":{\"@path\":\"/nav/stack\"},\"children\":[\"home\",\"form\"],\"weight\":1},"
                 "{\"id\":\"home\",\"component\":\"Breadcrumb\",\"separator\":\"chevron\",\"children\":[\"bar\",\"rail\",\"drawer\"]},"
                 "{\"id\":\"bar\",\"component\":\"NavBar\",\"route\":{\"@path\":\"/nav/route\"},\"children\":[\"item\"]},"
                 "{\"id\":\"item\",\"component\":\"NavItem\",\"label\":\"Home\",\"icon\":\"home\",\"route\":\"home\",\"badge\":\"3\","
                 "\"action\":{\"functionCall\":{\"@call\":\"navigate\",\"args\":{\"route\":\"form\",\"replace\":true}}}},"
                 "{\"id\":\"rail\",\"component\":\"NavigationRail\",\"route\":\"home\",\"children\":[\"back\"]},"
                 "{\"id\":\"back\",\"component\":\"NavItem\",\"label\":\"Back\",\"route\":\"home\","
                 "\"action\":{\"functionCall\":{\"@call\":\"back\",\"args\":{}}}},"
                 "{\"id\":\"drawer\",\"component\":\"Drawer\",\"variant\":\"modal\",\"open\":{\"@path\":\"/nav/open\"},\"children\":[\"crumb\"]},"
                 TEXT("crumb") ","
                 "{\"id\":\"form\",\"component\":\"Steps\",\"current\":1,\"direction\":\"vertical\",\"status\":\"error\",\"children\":[\"one\"]},"
                 TEXT("one") END;

static const char overlay_surface[] =
    SURFACE(OVERLAY) "{\"id\":\"root\",\"component\":\"Dialog\",\"title\":\"Edit\",\"open\":{\"@path\":\"/dialog\"},\"persistent\":true,"
                     "\"children\":[\"sheet\",\"pop\",\"toast\",\"ctx\"]},"
                     "{\"id\":\"sheet\",\"component\":\"Sheet\",\"title\":\"More\",\"open\":false,\"side\":\"end\",\"children\":[\"tip\"]},"
                     "{\"id\":\"tip\",\"component\":\"Tooltip\",\"text\":\"Hint\",\"placement\":\"above\",\"child\":\"hint\"}," TEXT("hint") ","
                     "{\"id\":\"pop\",\"component\":\"Popover\",\"open\":true,\"placement\":\"start\",\"children\":[\"menu\"]},"
                     "{\"id\":\"menu\",\"component\":\"Menu\",\"open\":{\"@path\":\"/menu\"},\"placement\":\"end\",\"children\":[\"cut\"]},"
                     "{\"id\":\"cut\",\"component\":\"MenuItem\",\"label\":\"Cut\",\"icon\":\"delete\",\"shortcut\":\"Ctrl+X\",\"destructive\":true,"
                     "\"action\":{\"event\":{\"name\":\"cut\"}}},"
                     "{\"id\":\"toast\",\"component\":\"Toast\",\"message\":\"Saved\",\"variant\":\"success\",\"open\":true,\"duration\":2000,"
                     "\"actionLabel\":\"Undo\",\"action\":{\"event\":{\"name\":\"undo\"}}},"
                     "{\"id\":\"ctx\",\"component\":\"ContextMenu\",\"children\":[\"area\"]}," TEXT("area") END;

static const char table_surface[] =
    SURFACE(TABLE) "{\"id\":\"root\",\"component\":\"Descriptions\",\"title\":\"Sales\",\"columns\":2,\"layout\":\"vertical\",\"bordered\":true,"
                   "\"children\":[\"item\",\"total\",\"pager\"]},"
                   "{\"id\":\"item\",\"component\":\"DescriptionItem\",\"label\":\"Rows\",\"span\":2,\"child\":\"grid\"},"
                   "{\"id\":\"grid\",\"component\":\"DataGrid\",\"rows\":{\"@path\":\"/rows\"},\"rowKey\":\"id\",\"sort\":\"name\",\"filter\":\"\","
                   "\"selection\":{\"@path\":\"/selected\"},\"selectionMode\":\"multiple\",\"action\":{\"event\":{\"name\":\"open\"}},"
                   "\"children\":[\"name\"],\"weight\":1},"
                   "{\"id\":\"name\",\"component\":\"DataColumn\",\"field\":\"name\",\"title\":\"Name\",\"type\":\"money\",\"width\":120,"
                   "\"align\":\"end\",\"pinned\":\"start\",\"editable\":false},"
                   "{\"id\":\"total\",\"component\":\"Statistic\",\"title\":\"Total\",\"value\":{\"@path\":\"/total\"},\"precision\":2,"
                   "\"prefix\":\"EUR \",\"suffix\":\"\",\"trend\":\"up\"},"
                   "{\"id\":\"pager\",\"component\":\"DataPager\",\"page\":0,\"pageSize\":20,\"total\":{\"@path\":\"/count\"},"
                   "\"action\":{\"functionCall\":{\"@call\":\"exportCsv\",\"args\":{\"grid\":\"grid\",\"fileName\":\"sales\"}}}}" END;

static void package_catalogs_are_known(ctest_t *test) {
    CHECK_EQ_U64(test, protocol_catalog_known_count, 8);
    CHECK(test, protocol_catalog_known[0] == &protocol_catalog_basic);
    CHECK(test, protocol_catalog_find(BASIC) == &protocol_catalog_basic);
    CHECK(test, protocol_catalog_find(NAV) == &protocol_catalog_nav);
    CHECK(test, protocol_catalog_find(OVERLAY) == &protocol_catalog_overlay);
    CHECK(test, protocol_catalog_find(TABLE) == &protocol_catalog_table);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.form.v1") == &protocol_catalog_form);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.display.v1") == &protocol_catalog_display);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.pos.v1") == &protocol_catalog_pos);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.chart.v1") == &protocol_catalog_chart);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.other.v1") == NULL);
    CHECK_EQ_U64(test, protocol_catalog_nav.type_count, 7);
    CHECK_EQ_U64(test, protocol_catalog_nav.function_count, 2);
    CHECK_EQ_U64(test, protocol_catalog_overlay.type_count, 8);
    CHECK_EQ_U64(test, protocol_catalog_overlay.function_count, 0);
    CHECK_EQ_U64(test, protocol_catalog_table.type_count, 6);
    CHECK_EQ_U64(test, protocol_catalog_table.function_count, 1);
    CHECK_EQ_U64(test, protocol_catalog_form.type_count, 8);
    CHECK_EQ_U64(test, protocol_catalog_form.function_count, 0);
    CHECK_EQ_U64(test, protocol_catalog_display.type_count, 5);
    CHECK_EQ_U64(test, protocol_catalog_display.function_count, 0);
    CHECK_EQ_U64(test, protocol_catalog_pos.type_count, 4);
    CHECK_EQ_U64(test, protocol_catalog_pos.function_count, 0);
    CHECK_EQ_U64(test, protocol_catalog_chart.type_count, 7);
    CHECK_EQ_U64(test, protocol_catalog_chart.function_count, 0);
}

static void package_hashes_are_their_schema_hashes(ctest_t *test) {
    CHECK_EQ_U64(test, protocol_catalog_nav.hash, 0x765eb70eb1d6c3deu);
    CHECK_EQ_U64(test, protocol_catalog_overlay.hash, 0x894573672fc7c500u);
    CHECK_EQ_U64(test, protocol_catalog_table.hash, 0x06f812174c9923e0u);
    CHECK_EQ_U64(test, protocol_catalog_form.hash, 0x231140194bea407du);
    CHECK_EQ_U64(test, protocol_catalog_display.hash, 0x2237c9d463b4dd8eu);
    CHECK_EQ_U64(test, protocol_catalog_pos.hash, 0xb9090ec9fd0e55aau);
    CHECK_EQ_U64(test, protocol_catalog_chart.hash, 0x3171e0e934ded3d2u);
}

static void package_catalogs_are_not_defaults(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE(NAV) END, 0, &capture);
    CHECK(test, capture_has(&capture, "\"CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/catalogId\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void nav_surface_passes(ctest_t *test) {
    run_known(true, nav_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 1 7 '" NAV "'\n"));
    CHECK(test, described("component 0 0 1 0 4 'root' 'NavHost'\nproperty 0 0 'route'#0 [ path:/nav/route ]\n"
                          "property 0 0 'routes'#1 [ s:home s:form list:2 ]\nproperty 0 0 'stack'#2 [ path:/nav/stack ]\n"
                          "children 0 0 'children' list 1 2\nproperty 0 0 'weight'#7 1\n"));
    CHECK(test, described("'home' 'Breadcrumb'\nproperty 0 1 'separator'#0 'chevron'\nchildren 0 1 'children' list 3 4 5\n"));
    CHECK(test, described("children 0 5 'children' list 8\ncomponent 0 8 0 0 1 'crumb' 'Text'\n"));
    CHECK(test, described("object:2 call:navigate/2.0 object:1 ] action\n"));
    CHECK(test, described("call:back/2.1 object:1 ] action\n"));
    CHECK(test, described("'form' 'Steps'\nproperty 0 2 'current'#0 1\nproperty 0 2 'direction'#1 'vertical'\n"
                          "property 0 2 'status'#2 'error'\nchildren 0 2 'children' list 9\n"));
    CHECK(test, described("property 0 6 'badge'#3 '3'\nproperty 0 6 'action'#4 "));
}

static void nav_refusals(ctest_t *test) {
    run_known(false, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavHost\",\"route\":\"a\",\"routes\":\"a\",\"children\":[]}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\"}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"NavTabs\"}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"Breadcrumb\",\"separator\":\"dot\",\"children\":[]}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/routes", MISMATCH)));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/route", MISSING)));
    CHECK(test, capture_has(&capture, UNKNOWN));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/separator", MISMATCH)));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void nav_calls_are_checked(ctest_t *test) {
    run_known(false, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\",\"route\":\"home\","
                                  "\"action\":{\"functionCall\":{\"@call\":\"navigate\",\"args\":{\"replace\":true}}}}" END SURFACE(NAV)
                                  "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\",\"route\":\"home\","
                                  "\"action\":{\"functionCall\":{\"@call\":\"navigate\",\"args\":{\"route\":\"a\",\"replace\":\"yes\"}}}}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/route", ABSENT_ARGUMENT)));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/replace", WRONG_ARGUMENT)));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

static void overlay_surface_passes(ctest_t *test) {
    run_known(true, overlay_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 2 8 '" OVERLAY "'\n"));
    CHECK(test, described("component 0 0 2 0 3 'root' 'Dialog'\nproperty 0 0 'title'#0 'Edit'\nproperty 0 0 'open'#1 [ path:/dialog ]\n"
                          "property 0 0 'persistent'#2 true\nchildren 0 0 'children' list 1 2 3 4\n"));
    CHECK(test, described("'tip' 'Tooltip'\nproperty 0 5 'text'#0 'Hint'\nproperty 0 5 'placement'#1 'above'\nchildren 0 5 'child' list 6\n"));
    CHECK(test, described("'menu' 'Menu'\nproperty 0 7 'open'#0 [ path:/menu ]\nproperty 0 7 'placement'#1 'end'\nchildren 0 7 'children' list 8\n"));
    CHECK(test, described("property 0 3 'duration'#3 2000\n"));
    CHECK(test, described("'ctx' 'ContextMenu'\nchildren 0 4 'children' list 9\n"));
}

static void overlay_refusals(ctest_t *test) {
    run_known(false, SURFACE(OVERLAY) "{\"id\":\"root\",\"component\":\"Toast\",\"message\":\"Hi\",\"open\":true,\"duration\":\"long\"}" END SURFACE(OVERLAY)
                     "{\"id\":\"root\",\"component\":\"Dialog\",\"children\":[]}" END SURFACE(OVERLAY)
                     "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"a\",\"content\":\"b\"}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/duration", MISMATCH)));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/open", MISSING)));
    CHECK(test, capture_has(&capture, UNKNOWN));
    CHECK_EQ_U64(test, protocol.errors, 3);
}

static void table_surface_passes(ctest_t *test) {
    run_known(true, table_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 3 6 '" TABLE "'\n"));
    CHECK(test, described("'root' 'Descriptions'\n"));
    CHECK(test, described("children 0 0 'children' list 1 2 3\n"));
    CHECK(test, described("'item' 'DescriptionItem'\nproperty 0 1 'label'#0 'Rows'\nproperty 0 1 'span'#1 2\nchildren 0 1 'child' list 4\n"));
    CHECK(test, described("children 0 4 'children' list 5\nproperty 0 4 'weight'#7 1\n"));
    CHECK(test, described("property 0 5 'width'#3 120\n"));
    CHECK(test, described("s:fileName s:sales object:2 call:exportCsv/4.0 object:1 ] action\n"));
}

static void table_refusals(ctest_t *test) {
    run_known(false, SURFACE(TABLE) "{\"id\":\"root\",\"component\":\"DataColumn\",\"field\":\"a\",\"width\":\"wide\"}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"DataPager\",\"page\":0}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"PivotGrid\"}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"DataPager\",\"page\":0,\"total\":1,"
                     "\"action\":{\"functionCall\":{\"@call\":\"exportCsv\",\"args\":{\"fileName\":\"a\"}}}}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/width", MISMATCH)));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/total", MISSING)));
    CHECK(test, capture_has(&capture, UNKNOWN));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/grid", ABSENT_ARGUMENT)));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

CTEST_SUITE("package", {"package_catalogs_are_known", package_catalogs_are_known},
            {"package_hashes_are_their_schema_hashes", package_hashes_are_their_schema_hashes},
            {"package_catalogs_are_not_defaults", package_catalogs_are_not_defaults}, {"nav_surface_passes", nav_surface_passes},
            {"nav_refusals", nav_refusals}, {"nav_calls_are_checked", nav_calls_are_checked},
            {"overlay_surface_passes", overlay_surface_passes}, {"overlay_refusals", overlay_refusals},
            {"table_surface_passes", table_surface_passes}, {"table_refusals", table_refusals})
