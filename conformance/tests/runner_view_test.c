#include <string.h>

#include "conformance/tests/runner/runner.h"
#include "ctest/ctest.h"

static ConformanceVerdict verdict;

static const char strings[] =
    "Text\000Column\000text\000Button\000child\000action\000Modal\000trigger\000content\000List";
static const CatalogLocation locations[] = {{43, catalog_kind_component_id, 0}, {51, catalog_kind_component_id, 1}};
static const CatalogType types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0, 0, 0},
                                    {5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
                                    {17, catalog_type_declared, 1, 2, 0, 0, 0, 0, 0, 0},
                                    {37, catalog_type_declared, 3, 2, 0, 0, 0, 0, 0, 2},
                                    {59, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty properties[] = {{12, catalog_kind_dynamic_string, catalog_property_required, 0, 0, 0},
                                              {24, catalog_kind_component_id, catalog_property_required, 0, 0, 0},
                                              {30, catalog_kind_action, catalog_property_required, 0, 0, 0},
                                              {43, catalog_kind_component_id, catalog_property_required, 0, 0, 0},
                                              {51, catalog_kind_component_id, catalog_property_required, 0, 0, 0}};
static const ProtocolCatalog view_basic = {
    .catalog_id = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json",
    .version = "1.0",
    .strings = strings,
    .types = types,
    .properties = properties,
    .type_count = 5,
    .flags = catalog_open_functions,
    .locations = locations,
    .hash = 0x5eed,
};
static const ProtocolCatalog *const view_catalogs[] = {&view_basic};

static ConformanceCase make_case(const ConformanceStep *steps, uint32_t count, const char *expected) {
    ConformanceCase test_case = {
        .suite = "suite",
        .name = "case",
        .action = action_nodes,
        .status = case_run,
        .strict = true,
        .catalogs = view_catalogs,
        .catalog_count = 1,
        .steps = steps,
        .step_count = count,
        .expected = expected,
    };
    return test_case;
}

static void check_pass(ctest_t *test, ConformanceCase test_case) {
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
}

static void check_fail(ctest_t *test, ConformanceCase test_case, const char *part) {
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, part) != NULL);
}

static const char *const a11y_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"dataModel\":{\"counter\":10},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"inc\",\"note\"]},"
    "{\"id\":\"inc\",\"component\":\"Button\",\"child\":\"inc_lbl\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\",\"step\":5}}}},"
    "{\"id\":\"inc_lbl\",\"component\":\"Text\",\"text\":\"Add\"},"
    "{\"id\":\"note\",\"component\":\"Text\",\"text\":\"Count\","
    "\"@accessibility\":{\"description\":{\"@path\":\"/counter\"}}}]}}",
    NULL};
static const ConformanceStep a11y_steps[] = {{a11y_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                             {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_a11y_path_reads_mutated_data(ctest_t *test) {
    check_pass(test, make_case(a11y_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"increment\":true,\"steps\":["
                               "{\"a11y\":[{\"id\":\"note\",\"model\":{\"description\":10}}]},"
                               "{\"tap\":\"inc\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":15}],"
                               "\"a11y\":[{\"id\":\"note\",\"model\":{\"description\":15}}]}]}"));
    check_fail(test, make_case(a11y_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"increment\":true,\"steps\":["
                               "{\"a11y\":[{\"id\":\"note\",\"model\":{\"description\":10}}]},"
                               "{\"tap\":\"inc\",\"actions\":[],\"a11y\":[{\"id\":\"note\",\"model\":{\"description\":10}}]}]}"),
               "accessibility attribute differs: description");
}

static const char *const inc_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"dataModel\":{\"counter\":10},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"by_amount\",\"by_default\",\"by_zero_step\",\"by_zero_amount\",\"both\"]},"
    "{\"id\":\"by_amount\",\"component\":\"Button\",\"child\":\"lbl1\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\",\"amount\":5}}}},"
    "{\"id\":\"by_default\",\"component\":\"Button\",\"child\":\"lbl2\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\"}}}},"
    "{\"id\":\"by_zero_step\",\"component\":\"Button\",\"child\":\"lbl3\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\",\"step\":0}}}},"
    "{\"id\":\"by_zero_amount\",\"component\":\"Button\",\"child\":\"lbl4\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\",\"amount\":0}}}},"
    "{\"id\":\"both\",\"component\":\"Button\",\"child\":\"lbl5\","
    "\"action\":{\"functionCall\":{\"@call\":\"incrementCounter\",\"args\":{\"path\":\"/counter\",\"step\":2,\"amount\":7}}}},"
    "{\"id\":\"lbl1\",\"component\":\"Text\",\"text\":\"1\"},{\"id\":\"lbl2\",\"component\":\"Text\",\"text\":\"2\"},"
    "{\"id\":\"lbl3\",\"component\":\"Text\",\"text\":\"3\"},{\"id\":\"lbl4\",\"component\":\"Text\",\"text\":\"4\"},"
    "{\"id\":\"lbl5\",\"component\":\"Text\",\"text\":\"5\"}]}}",
    NULL};
static const ConformanceStep inc_steps[] = {{inc_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                            {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                            {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                            {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                            {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                            {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_increment_amount_and_default(ctest_t *test) {
    check_pass(test, make_case(inc_steps, 6,
                               "{\"surface\":\"s\",\"booleans\":{},\"increment\":true,\"steps\":[{},"
                               "{\"tap\":\"by_amount\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":15}]},"
                               "{\"tap\":\"by_default\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":16}]},"
                               "{\"tap\":\"by_zero_step\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":16}]},"
                               "{\"tap\":\"by_zero_amount\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":16}]},"
                               "{\"tap\":\"both\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":18}]}]}"));
    check_fail(test, make_case(inc_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"increment\":true,\"steps\":[{},"
                               "{\"tap\":\"by_amount\",\"actions\":[],\"data\":[{\"path\":\"/counter\",\"value\":10}]}]}"),
               "data differs at /counter");
}

static const char *const modal_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"open\",\"content\":\"body\"},"
    "{\"id\":\"open\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"open_modal\"}}},"
    "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Open\"},{\"id\":\"body\",\"component\":\"Text\",\"text\":\"Inside\"}]}}",
    NULL};
static const ConformanceStep modal_steps[] = {{modal_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                              {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_modal_preserves_trigger_child_identity(ctest_t *test) {
    check_pass(test, make_case(modal_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},"
                               "{\"tap\":\"open\",\"actions\":[{\"name\":\"open_modal\",\"surfaceId\":\"s\","
                               "\"sourceComponentId\":\"open\",\"context\":{}}],\"same\":[0,1,3],\"fresh\":[2]}]}"));
    check_fail(test, make_case(modal_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{\"tap\":\"open\",\"fresh\":[3]}]}"),
               "not a new node");
}

static const char *const sibling_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"dlg\",\"other\"]},"
    "{\"id\":\"dlg\",\"component\":\"Modal\",\"trigger\":\"open\",\"content\":\"body\"},"
    "{\"id\":\"other\",\"component\":\"Column\",\"children\":[\"other_lbl\"]},"
    "{\"id\":\"open\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"open_modal\"}}},"
    "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Open\"},"
    "{\"id\":\"body\",\"component\":\"Text\",\"text\":\"Inside\"},"
    "{\"id\":\"other_lbl\",\"component\":\"Text\",\"text\":\"Side\"}]}}",
    NULL};
static const ConformanceStep sibling_steps[] = {{sibling_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                                {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_modal_preserves_shifted_sibling_identity(ctest_t *test) {
    check_pass(test, make_case(sibling_steps, 2,
                               "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},"
                               "{\"tap\":\"open\",\"actions\":[{\"name\":\"open_modal\",\"surfaceId\":\"s\","
                               "\"sourceComponentId\":\"open\",\"context\":{}}],\"same\":[0,1,2,3,5,6],\"fresh\":[4]}]}"));
}

static const char *const relative_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"dataModel\":{\"desc\":\"Root\",\"items\":[{\"desc\":\"Item\"}]},\"components\":["
    "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"componentId\":\"row\",\"path\":\"/items\"}},"
    "{\"id\":\"row\",\"component\":\"Text\",\"text\":{\"@path\":\"desc\"},"
    "\"@accessibility\":{\"description\":{\"@path\":\"desc\"},\"label\":{\"@path\":\"/desc\"}}}]}}",
    NULL};
static const ConformanceStep relative_steps[] = {{relative_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_a11y_relative_path_uses_item_context(ctest_t *test) {
    check_pass(test, make_case(relative_steps, 1,
                               "{\"surface\":\"s\",\"booleans\":{},\"steps\":["
                               "{\"a11y\":[{\"id\":\"row\",\"model\":{\"description\":\"Item\",\"label\":\"Root\"}}]}]}"));
    check_fail(test, make_case(relative_steps, 1,
                               "{\"surface\":\"s\",\"booleans\":{},\"steps\":["
                               "{\"a11y\":[{\"id\":\"row\",\"model\":{\"description\":\"Root\"}}]}]}"),
               "accessibility attribute differs: description");
}

CTEST_SUITE("conformance_runner_view",
            {"view_a11y_path_reads_mutated_data", view_a11y_path_reads_mutated_data},
            {"view_a11y_relative_path_uses_item_context", view_a11y_relative_path_uses_item_context},
            {"view_increment_amount_and_default", view_increment_amount_and_default},
            {"view_modal_preserves_trigger_child_identity", view_modal_preserves_trigger_child_identity},
            {"view_modal_preserves_shifted_sibling_identity", view_modal_preserves_shifted_sibling_identity})
