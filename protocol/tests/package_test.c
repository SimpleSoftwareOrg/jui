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
#define FORM "io.github.simplesoftwareorg.jui.form.v1"
#define NAV "io.github.simplesoftwareorg.jui.nav.v1"
#define OVERLAY "io.github.simplesoftwareorg.jui.overlay.v1"
#define TABLE "io.github.simplesoftwareorg.jui.table.v1"
#define MARK "io.github.simplesoftwareorg.jui.mark.v1"
#define TRACK "io.github.simplesoftwareorg.jui.track.v1"
#define CHART "io.github.simplesoftwareorg.jui.chart.v1"
#define EDIT "io.github.simplesoftwareorg.jui.edit.v1"
#define CREATE(surface, catalog) "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"" surface "\",\"catalogId\":\"" catalog "\"}}\n"
#define SURFACE(catalog) "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" catalog "\",\"components\":["
#define END "]}}\n"
#define TEXT(ident) "{\"id\":\"" ident "\",\"component\":\"Text\",\"@catalogId\":\"" BASIC "\",\"text\":\"x\"}"
#define REFUSED(code, path, message) "\"" code "\",\"surfaceId\":\"s\",\"path\":\"/components/0" path "\",\"message\":\"" message "\""
#define MISSING(name) "\\\"" name "\\\" is missing"
#define ARGS "/action/functionCall/args"
#define ABSENT_ARGUMENT "Function call is missing a required argument"
#define WRONG_ARGUMENT "Argument does not match the function's schema"
#define UNKNOWN(type) REFUSED("VALIDATION_FAILED", "/component", "root (" type "): Unknown component type for the catalog")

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
                   "\"align\":\"end\",\"pinned\":\"start\"},"
                   "{\"id\":\"total\",\"component\":\"Statistic\",\"title\":\"Total\",\"value\":{\"@path\":\"/total\"},\"precision\":2,"
                   "\"prefix\":\"EUR \",\"suffix\":\"\",\"trend\":\"up\"},"
                   "{\"id\":\"pager\",\"component\":\"DataPager\",\"page\":0,\"pageSize\":20,\"total\":{\"@path\":\"/count\"},"
                   "\"action\":{\"functionCall\":{\"@call\":\"exportCsv\",\"args\":{\"grid\":\"grid\",\"fileName\":\"sales\"}}}}" END;

typedef struct {
    const char *catalog_id;
    const ProtocolCatalog *catalog;
    uint32_t types;
    uint32_t functions;
    uint64_t hash;
} KnownCatalog;

static const KnownCatalog known_catalogs[] = {
    {NAV, &protocol_catalog_nav, 8, 2, 0x5bd00f6a5c5cd26bu},
    {OVERLAY, &protocol_catalog_overlay, 8, 0, 0x93a000e6c1842032u},
    {TABLE, &protocol_catalog_table, 6, 2, 0xbf10d7687001eb16u},
    {"io.github.simplesoftwareorg.jui.form.v1", &protocol_catalog_form, 10, 1, 0x88b821a5464e12b6u},
    {"io.github.simplesoftwareorg.jui.display.v1", &protocol_catalog_display, 6, 0, 0x7b90fc27e6963226u},
    {"io.github.simplesoftwareorg.jui.pos.v1", &protocol_catalog_pos, 4, 1, 0x0015e9af6f87da71u},
    {"io.github.simplesoftwareorg.jui.chart.v1", &protocol_catalog_chart, 7, 0, 0x6657ce333a62b6f7u},
    {"io.github.simplesoftwareorg.jui.edit.v1", &protocol_catalog_edit, 1, 2, 0x4b5182bb1ebbdabbu},
    {"io.github.simplesoftwareorg.jui.log.v1", &protocol_catalog_log, 1, 0, 0x9df62e8f2b716001u},
    {"io.github.simplesoftwareorg.jui.dock.v1", &protocol_catalog_dock, 2, 0, 0x56d1e8a9a153019fu},
    {"io.github.simplesoftwareorg.jui.work.v1", &protocol_catalog_work, 7, 0, 0x62029295aa184185u},
    {"io.github.simplesoftwareorg.jui.code.v1", &protocol_catalog_code, 1, 0, 0x662534fdb08279c0u},
    {"io.github.simplesoftwareorg.jui.track.v1", &protocol_catalog_track, 2, 0, 0x63fb23993279d14eu},
    {"io.github.simplesoftwareorg.jui.mark.v1", &protocol_catalog_mark, 2, 0, 0x34b263fe5d20979au},
};

static void form_days_word_is_listed(ctest_t *test) {
    run_known(true, SURFACE(FORM) "{\"id\":\"root\",\"component\":\"Calendar\",\"value\":\"2027-01-09\",\"days\":\"boxes\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("'days'#13 2\n"));
    run_known(true, SURFACE(FORM) "{\"id\":\"root\",\"component\":\"Calendar\",\"value\":\"2027-01-09\",\"days\":\"weeks\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/days",
            "root (Calendar): \\\"days\\\" is \\\"weeks\\\"; one of signs, boxes")));
}

static void package_catalogs_are_known(ctest_t *test) {
    CHECK_EQ_U64(test, protocol_catalog_known_count, 1 + sizeof known_catalogs / sizeof known_catalogs[0]);
    CHECK(test, protocol_catalog_known[0] == &protocol_catalog_basic);
    CHECK(test, protocol_catalog_find(BASIC) == &protocol_catalog_basic);
    CHECK(test, protocol_catalog_find("io.github.simplesoftwareorg.jui.other.v1") == NULL);
    for (size_t index = 0; index < sizeof known_catalogs / sizeof known_catalogs[0]; index++) {
        const KnownCatalog *known = &known_catalogs[index];
        CHECK(test, protocol_catalog_find(known->catalog_id) == known->catalog);
        CHECK_EQ_U64(test, known->catalog->type_count, known->types);
        CHECK_EQ_U64(test, known->catalog->function_count, known->functions);
        CHECK_EQ_U64(test, known->catalog->hash, known->hash);
    }
}

static void basic_text_field_extensions(ctest_t *test) {
    run_known(true, SURFACE(BASIC) "{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"Name\",\"value\":\"x\","
                    "\"readOnly\":true,\"maxLength\":{\"@path\":\"/max\"}}" END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("'readOnly'"));
    CHECK(test, described("'maxLength'"));
    run_known(true, SURFACE(BASIC) "{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"Name\",\"value\":\"x\","
                    "\"readOnly\":\"yes\"}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/readOnly",
            "root (TextField): \\\"readOnly\\\" is a string; true or false or {\\\"@path\\\"}")));
}

#define SAVE "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"label\",\"action\":{\"event\":{\"name\":\"save\"}},"
#define PICK "{\"id\":\"root\",\"component\":\"List\",\"children\":[\"save\"],"

static void basic_shortcut_and_selection_extensions(ctest_t *test) {
    run_known(true, SURFACE(BASIC) PICK "\"juiSelection\":{\"@path\":\"/selected\"},\"juiSelectionMode\":\"multiple\",\"juiRows\":true},"
                    SAVE "\"juiShortcut\":\"Mod+S\"}," TEXT("label") END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("'juiSelection'#4 [ path:/selected ]"));
    CHECK(test, described("'juiSelectionMode'#5 'multiple'"));
    CHECK(test, described("'juiRows'#6 true"));
    CHECK(test, described("'juiShortcut'#4 'Mod+S'"));
}

static void basic_extension_shapes_are_checked(ctest_t *test) {
    static const char *const cases[][3] = {
        {PICK "\"juiSelection\":\"selected\"}," SAVE "\"juiShortcut\":\"Mod+S\"},", "/components/0/juiSelection",
            "root (List): \\\"juiSelection\\\" is a string; {\\\"@path\\\"}"},
        {PICK "\"juiSelection\":{\"@call\":\"formatString\",\"args\":{\"value\":\"x\"}}}," SAVE "\"juiShortcut\":\"F2\"},", "/components/0/juiSelection",
            "root (List): \\\"juiSelection\\\" is a call; {\\\"@path\\\"}"},
        {PICK "\"juiSelectionMode\":\"many\"}," SAVE "\"juiShortcut\":\"F2\"},", "/components/0/juiSelectionMode",
            "root (List): \\\"juiSelectionMode\\\" is \\\"many\\\"; one of single, multiple"},
        {PICK "\"juiSelectionMode\":{\"@path\":\"/mode\"}}," SAVE "\"juiShortcut\":\"F2\"},", "/components/0/juiSelectionMode",
            "root (List): \\\"juiSelectionMode\\\" is a path; one of single, multiple"},
        {PICK "\"juiRows\":{\"@path\":\"/rows\"}}," SAVE "\"juiShortcut\":\"F2\"},", "/components/0/juiRows",
            "root (List): \\\"juiRows\\\" is a path; true or false"},
        {PICK "\"juiRows\":\"yes\"}," SAVE "\"juiShortcut\":\"F2\"},", "/components/0/juiRows",
            "root (List): \\\"juiRows\\\" is \\\"yes\\\"; true or false"},
        {PICK "\"juiSelectionMode\":\"single\"}," SAVE "\"juiTone\":\"success\"},", "/components/1/juiTone",
            "save (Button): \\\"juiTone\\\" is \\\"success\\\"; one of error"},
        {PICK "\"juiSelectionMode\":\"single\"}," SAVE "\"juiShortcut\":5},", "/components/1/juiShortcut",
            "save (Button): \\\"juiShortcut\\\" is a number; a string or {\\\"@path\\\"}"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        input_start();
        input_put(SURFACE(BASIC));
        input_put(cases[i][0]);
        input_put(TEXT("label") END);
        run_known(true, input_text());
        CHECK(test, capture_has(&capture, cases[i][1]));
        CHECK(test, capture_has(&capture, cases[i][2]));
    }
}

static void package_catalogs_are_not_defaults(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE(NAV) END, 0, &capture);
    CHECK(test, capture_has(&capture, "\"CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/catalogId\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void catalogs_take_slots_in_order_of_use(ctest_t *test) {
    run_known(true, SURFACE(BASIC) "{\"id\":\"root\",\"component\":\"HistoryButton\",\"@catalogId\":\"" EDIT "\",\"direction\":\"redo\","
                    "\"child\":\"label\"}," TEXT("label") END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 0 18 '" BASIC "'\ncatalog 1 1 '" EDIT "'\n"));
    CHECK(test, described("component 0 0 1 0 1 'root' 'HistoryButton'\nproperty 0 0 'direction'#0 2\n"));
}

static void known_catalogs_fit_one_connection(ctest_t *test) {
    run_known(true, CREATE("a", BASIC) CREATE("b", NAV) CREATE("c", OVERLAY) CREATE("d", TABLE) CREATE("e", "io.github.simplesoftwareorg.jui.form.v1")
                    CREATE("f", "io.github.simplesoftwareorg.jui.display.v1") CREATE("g", "io.github.simplesoftwareorg.jui.pos.v1")
                    CREATE("h", "io.github.simplesoftwareorg.jui.chart.v1") CREATE("i", EDIT));
    CHECK(test, described("catalog 7 7 'io.github.simplesoftwareorg.jui.chart.v1'\n"));
    CHECK(test, described("catalog 8 1 '" EDIT "'\n"));
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void basic_enums_stay_names(ctest_t *test) {
    run_known(true, SURFACE(BASIC) "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\",\"variant\":\"caption\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("'variant'#1 'caption'\n"));
}

static void nav_surface_passes(ctest_t *test) {
    run_known(true, nav_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 0 8 '" NAV "'\n"));
    CHECK(test, described("component 0 0 0 0 4 'root' 'NavHost'\nproperty 0 0 'route'#0 [ path:/nav/route ]\n"
                          "property 0 0 'routes'#1 [ s:home s:form list:2 ]\nproperty 0 0 'stack'#2 [ path:/nav/stack ]\n"
                          "children 0 0 'children' list 1 2\nproperty 0 0 'weight'#7 1\n"));
    CHECK(test, described("'home' 'Breadcrumb'\nproperty 0 1 'separator'#0 2\nchildren 0 1 'children' list 3 4 5\n"));
    CHECK(test, described("children 0 5 'children' list 8\ncomponent 0 8 1 0 1 'crumb' 'Text'\n"));
    CHECK(test, described("object:2 call:navigate/1.0 object:1 ] action\n"));
    CHECK(test, described("call:back/1.1 object:1 ] action\n"));
    CHECK(test, described("'form' 'Steps'\nproperty 0 2 'current'#0 1\nproperty 0 2 'direction'#1 2\n"
                          "property 0 2 'status'#2 2\nchildren 0 2 'children' list 9\n"));
    CHECK(test, described("property 0 6 'badge'#3 '3'\nproperty 0 6 'action'#4 "));
}

static void nav_refusals(ctest_t *test) {
    run_known(false, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavHost\",\"route\":\"a\",\"routes\":\"a\",\"children\":[]}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\"}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"NavTabs\"}" END SURFACE(NAV)
                     "{\"id\":\"root\",\"component\":\"Breadcrumb\",\"separator\":\"dot\",\"children\":[]}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/routes", "root (NavHost): \\\"routes\\\" is \\\"a\\\"; a list")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/route", "root (NavItem): " MISSING("route"))));
    CHECK(test, capture_has(&capture, UNKNOWN("NavTabs")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/separator",
            "root (Breadcrumb): \\\"separator\\\" is \\\"dot\\\"; one of slash, chevron")));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void nav_calls_are_checked(ctest_t *test) {
    run_known(false, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\",\"route\":\"home\","
                                  "\"action\":{\"functionCall\":{\"@call\":\"navigate\",\"args\":{\"replace\":true}}}}" END SURFACE(NAV)
                                  "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Home\",\"route\":\"home\","
                                  "\"action\":{\"functionCall\":{\"@call\":\"navigate\",\"args\":{\"route\":\"a\",\"replace\":\"yes\"}}}}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/route", "root (NavItem): " ABSENT_ARGUMENT)));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/replace", "root (NavItem): " WRONG_ARGUMENT)));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

static void overlay_surface_passes(ctest_t *test) {
    run_known(true, overlay_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 0 8 '" OVERLAY "'\n"));
    CHECK(test, described("component 0 0 0 0 3 'root' 'Dialog'\nproperty 0 0 'title'#0 'Edit'\nproperty 0 0 'open'#1 [ path:/dialog ]\n"
                          "property 0 0 'persistent'#2 true\nchildren 0 0 'children' list 1 2 3 4\n"));
    CHECK(test, described("'tip' 'Tooltip'\nproperty 0 5 'text'#0 'Hint'\nproperty 0 5 'placement'#1 2\nchildren 0 5 'child' list 6\n"));
    CHECK(test, described("'menu' 'Menu'\nproperty 0 7 'open'#0 [ path:/menu ]\nproperty 0 7 'placement'#1 4\nchildren 0 7 'children' list 8\n"));
    CHECK(test, described("property 0 3 'duration'#3 2000\n"));
    CHECK(test, described("'ctx' 'ContextMenu'\nchildren 0 4 'children' list 9\n"));
}

static void overlay_refusals(ctest_t *test) {
    run_known(false, SURFACE(OVERLAY) "{\"id\":\"root\",\"component\":\"Toast\",\"message\":\"Hi\",\"open\":true,\"duration\":\"long\"}" END SURFACE(OVERLAY)
                     "{\"id\":\"root\",\"component\":\"Dialog\",\"children\":[]}" END SURFACE(OVERLAY)
                     "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"a\",\"content\":\"b\"}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/duration", "root (Toast): \\\"duration\\\" is \\\"long\\\"; a number")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/open", "root (Dialog): " MISSING("open"))));
    CHECK(test, capture_has(&capture, "root (Modal): Unknown component type for the catalog; send it with \\\"@catalogId\\\": \\\"" BASIC "\\\"\""));
    CHECK_EQ_U64(test, protocol.errors, 3);
}

static void a_former_property_is_left_out_and_told(ctest_t *test) {
    run_known(false, SURFACE(TABLE) "{\"id\":\"root\",\"component\":\"DataColumn\",\"field\":\"a\",\"editable\":true}" END);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, protocol.refused, 0);
    CHECK(test, capture_has(&capture, "root (DataColumn): \\\"editable\\\" is unknown; one of field"));
    CHECK(test, capture_has(&capture, "; left out\""));
    CHECK(test, described("'root' 'DataColumn'\nproperty 0 0 'field'#0 'a'\n"));
}

#define UNDRAWN "this type is not drawn yet; only its words and what is inside it are shown"
#define ROWS "{\"@path\":\"/r\"}"
#define STEP_MAP(ident) "{\"id\":\"" ident "\",\"component\":\"StepMap\",\"label\":\"Steps\",\"steps\":" ROWS ",\"rows\":" ROWS ",\"marks\":" ROWS "}"
#define COMPARE(ident) "{\"id\":\"" ident "\",\"component\":\"Compare\",\"@catalogId\":\"" MARK "\",\"label\":\"Two\",\"labels\":[],\"children\":[]}"

static void a_part_that_is_not_drawn_yet_is_told_once_for_its_type(ctest_t *test) {
    run_known(false, SURFACE(TRACK) STEP_MAP("root") "," STEP_MAP("two") "," COMPARE("three") "," COMPARE("four") END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "", "root (StepMap): " UNDRAWN)));
    CHECK(test, capture_has(&capture, "three (Compare): " UNDRAWN));
    CHECK(test, described("'root' 'StepMap'"));
    CHECK_EQ_U64(test, protocol.errors, 2);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

#define LIST_OF(ident) "{\"id\":\"root\",\"component\":\"List\",\"@catalogId\":\"" BASIC "\",\"children\":[\"" ident "\",\"map\"]}"
#define HEAVY(ident) "{\"id\":\"" ident "\",\"component\":\"Text\",\"@catalogId\":\"" BASIC "\",\"text\":\"Go\",\"weight\":1}"

static void a_component_named_as_the_undrawn_type_is_told_for_its_weight(ctest_t *test) {
    run_known(false, SURFACE(TRACK) LIST_OF("StepMap") "," HEAVY("StepMap") "," STEP_MAP("map") END);
    CHECK(test, capture_has(&capture, "map (StepMap): " UNDRAWN));
    CHECK(test, capture_has(&capture, "StepMap: \\\"weight\\\" counts only directly in a Row or Column"));
    CHECK_EQ_U64(test, protocol.errors, 2);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void table_surface_passes(ctest_t *test) {
    run_known(true, table_surface);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described("catalog 0 6 '" TABLE "'\n"));
    CHECK(test, described("'root' 'Descriptions'\n"));
    CHECK(test, described("children 0 0 'children' list 1 2 3\n"));
    CHECK(test, described("'item' 'DescriptionItem'\nproperty 0 1 'label'#0 'Rows'\nproperty 0 1 'span'#1 2\nchildren 0 1 'child' list 4\n"));
    CHECK(test, described("children 0 4 'children' list 5\nproperty 0 4 'weight'#7 1\n"));
    CHECK(test, described("property 0 5 'width'#3 120\n"));
    CHECK(test, described("s:fileName s:sales object:2 call:exportCsv/1.0 object:1 ] action\n"));
}

static void table_refusals(ctest_t *test) {
    run_known(false, SURFACE(TABLE) "{\"id\":\"root\",\"component\":\"DataColumn\",\"field\":\"a\",\"width\":\"wide\"}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"DataPager\",\"page\":0}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"PivotGrid\"}" END SURFACE(TABLE)
                     "{\"id\":\"root\",\"component\":\"DataPager\",\"page\":0,\"total\":1,"
                     "\"action\":{\"functionCall\":{\"@call\":\"exportCsv\",\"args\":{\"fileName\":\"a\"}}}}" END);
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/width", "root (DataColumn): \\\"width\\\" is \\\"wide\\\"; a number")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/total", "root (DataPager): " MISSING("total"))));
    CHECK(test, capture_has(&capture, UNKNOWN("PivotGrid")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", ARGS "/grid", "root (DataPager): " ABSENT_ARGUMENT)));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void catalogs_are_added_later(ctest_t *test) {
    static const ProtocolCatalog *const first[] = {&protocol_catalog_basic};
    static const ProtocolCatalog *const later[] = {&protocol_catalog_basic, &protocol_catalog_nav};
    static const ProtocolCatalog *const twice[] = {&protocol_catalog_basic, &protocol_catalog_nav, &protocol_catalog_nav};
    static const ProtocolCatalog *const other[] = {&protocol_catalog_nav, &protocol_catalog_basic};
    harness_open(&protocol, true, first, 1);
    harness_reset(&capture);
    harness_run(&protocol, CREATE("b", BASIC) SURFACE(NAV) END, 0, &capture);
    CHECK(test, capture_has(&capture, "CATALOG_NOT_FOUND"));
    CHECK(test, described("create 0 0 0 'b' '" BASIC "'"));
    CHECK_EQ_U64(test, protocol_add_catalogs(&protocol, other, 2), records_code_catalog_error);
    CHECK_EQ_U64(test, protocol_add_catalogs(&protocol, twice, 3), records_code_catalog_error);
    CHECK_EQ_U64(test, protocol_add_catalogs(&protocol, later, 2), 0);
    CHECK_EQ_U64(test, protocol_add_catalogs(&protocol, later, 1), records_code_catalog_error);
    CHECK_EQ_U64(test, protocol_add_catalogs(&protocol, protocol_catalog_known, protocol_catalog_known_count), 0);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE(NAV) END CREATE("e", EDIT), 0, &capture);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK(test, described("create 1 1 0 's' '" NAV "'"));
    CHECK(test, described("create 2 2 0 'e' '" EDIT "'"));
}

#define STATISTIC(precision) SURFACE(TABLE) "{\"id\":\"root\",\"component\":\"Statistic\",\"value\":1,\"precision\":" precision "}" END
#define KPI(decimals) SURFACE(CHART) "{\"id\":\"root\",\"component\":\"Kpi\",\"value\":1,\"decimals\":" decimals "}" END

static void decimals_that_cannot_be_written_are_refused(ctest_t *test) {
    run_known(false, STATISTIC("15"));
    CHECK_EQ_U64(test, protocol.errors, 0);
    run_known(false, KPI("15"));
    CHECK_EQ_U64(test, protocol.errors, 0);
    run_known(false, STATISTIC("16") KPI("16"));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/precision", "root (Statistic): \\\"precision\\\" is 16; at most 15")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/decimals", "root (Kpi): \\\"decimals\\\" is 16; at most 15")));
    run_known(false, STATISTIC("-1") KPI("-1"));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/precision", "root (Statistic): \\\"precision\\\" is -1; at least 0")));
    CHECK(test, capture_has(&capture, REFUSED("VALIDATION_FAILED", "/decimals", "root (Kpi): \\\"decimals\\\" is -1; at least 0")));
}

static void local_bar_is_only_in_our_four_catalogs(ctest_t *test) {
    static const char *const cases[] = {
        SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Bar\",\"route\":\"bar\",\"icon\":\"localBar\"}" END,
        SURFACE(OVERLAY) "{\"id\":\"root\",\"component\":\"MenuItem\",\"label\":\"Bar\",\"icon\":\"localBar\",\"action\":{\"event\":{\"name\":\"bar\"}}}" END,
        SURFACE("io.github.simplesoftwareorg.jui.pos.v1")
            "{\"id\":\"root\",\"component\":\"ProductTile\",\"label\":\"Bar\",\"icon\":\"localBar\",\"action\":{\"event\":{\"name\":\"bar\"}}}" END,
        SURFACE("io.github.simplesoftwareorg.jui.display.v1")
            "{\"id\":\"root\",\"component\":\"TreeItem\",\"label\":\"Bar\",\"key\":\"bar\",\"icon\":\"localBar\"}" END,
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        run_known(true, cases[i]);
        CHECK_EQ_U64(test, protocol.errors, 0);
        CHECK(test, described(" 60\n"));
    }
    run_known(true, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Warn\",\"route\":\"warn\",\"icon\":\"warning\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, described(" 59\n"));
    run_known(true, SURFACE(NAV) "{\"id\":\"root\",\"component\":\"NavItem\",\"label\":\"Bad\",\"route\":\"bad\",\"icon\":\"nope\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, "\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/icon\","
                                      "\"message\":\"root (NavItem): \\\"icon\\\" is \\\"nope\\\"; one of accountCircle"));
    run_known(true, SURFACE(BASIC) "{\"id\":\"root\",\"component\":\"Icon\",\"name\":\"localBar\"}" END);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, "\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/name\","
                                      "\"message\":\"root (Icon): \\\"name\\\" is \\\"localBar\\\"; one of accountCircle"));
}

CTEST_SUITE("package", {"package_catalogs_are_known", package_catalogs_are_known},
            {"form_days_word_is_listed", form_days_word_is_listed},
            {"local_bar_is_only_in_our_four_catalogs", local_bar_is_only_in_our_four_catalogs},
            {"catalogs_are_added_later", catalogs_are_added_later},
            {"package_catalogs_are_not_defaults", package_catalogs_are_not_defaults},
            {"basic_text_field_extensions", basic_text_field_extensions},
            {"basic_shortcut_and_selection_extensions", basic_shortcut_and_selection_extensions},
            {"basic_extension_shapes_are_checked", basic_extension_shapes_are_checked}, {"nav_surface_passes", nav_surface_passes},
            {"catalogs_take_slots_in_order_of_use", catalogs_take_slots_in_order_of_use},
            {"known_catalogs_fit_one_connection", known_catalogs_fit_one_connection}, {"basic_enums_stay_names", basic_enums_stay_names},
            {"nav_refusals", nav_refusals}, {"nav_calls_are_checked", nav_calls_are_checked},
            {"overlay_surface_passes", overlay_surface_passes}, {"overlay_refusals", overlay_refusals},
            {"a_former_property_is_left_out_and_told", a_former_property_is_left_out_and_told},
            {"a_part_that_is_not_drawn_yet_is_told_once_for_its_type", a_part_that_is_not_drawn_yet_is_told_once_for_its_type},
            {"a_component_named_as_the_undrawn_type_is_told_for_its_weight", a_component_named_as_the_undrawn_type_is_told_for_its_weight},
            {"table_surface_passes", table_surface_passes}, {"table_refusals", table_refusals},
            {"decimals_that_cannot_be_written_are_refused", decimals_that_cannot_be_written_are_refused})
