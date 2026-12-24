#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "platform/native/packages/packages.h"

enum { error_bytes = 1024, oversized_types = 300, table_hash = 0x5eed1e55u };

static const char other_id[] = "https://example.org/other";
static const char extra_id[] = "https://example.org/extra";
static const char other_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"https://example.org/other\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\"}]}}\n";
static const char extra_surface[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"e\",\"catalogId\":\"https://example.org/extra\"}}\n";
static const char basic_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"b\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"b\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\"}]}}\n";

static SdkSize extra_measure(SdkNode node, SdkSize max) {
    (void)node;
    return max;
}

static void extra_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

static const SdkComponent extra_components[] = {{0, extra_measure, extra_paint, 0, 0}};
static const SdkPackage extra_package = {.abi_hash = sdk_abi_hash, .component_count = 1, .components = extra_components};

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const char *const extra_names[] = {"Extra"};
static const SdkPackage hashed_package = {.abi_hash = sdk_abi_hash, .catalog_hash = table_hash, .component_count = 1, .components = extra_components};
static const ProtocolCatalog extra_table = {.catalog_id = extra_id, .version = "1.0", .flags = catalog_open_components | catalog_open_functions,
                                            .hash = 0x0123456700000000u | table_hash};

static const PackagesEntry app_entries[] = {
    {jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL},
    {extra_id, &extra_package, extra_names, 1, NULL},
};

const PackagesList packages_of_app = {app_entries, 1};
static const PackagesList with_extra = {app_entries, 2};
static const char *const other_names[] = {"Text"};
static const PackagesEntry known_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}, {other_id, NULL, other_names, 1, NULL}};
static const PackagesList with_other = {known_entries, 2};
static const PackagesEntry table_entries[] = {{extra_id, &hashed_package, extra_names, 1, &extra_table}};
static const PackagesList with_table = {table_entries, 1};
static const PackagesEntry tableless_entries[] = {{extra_id, &hashed_package, extra_names, 1, NULL}};
static const PackagesList without_table = {tableless_entries, 1};
static const PackagesEntry oversized_entries[] = {{extra_id, &extra_package, extra_names, oversized_types, NULL}};
static const PackagesList oversized = {oversized_entries, 1};
static const PackagesEntry nameless_entries[] = {{extra_id, &extra_package, NULL, 1, NULL}};
static const PackagesList nameless = {nameless_entries, 1};

static Protocol protocol;
static JuiEngine engine;
static PackagesProtocol linked;
static _Alignas(8) uint8_t error_storage[error_bytes];
static RecordsWriter errors;

static bool contains(const uint8_t *bytes, uint32_t length, const char *text) {
    size_t size = strlen(text);
    for (uint32_t i = 0; size <= length && i <= length - size; i++) {
        if (memcmp(bytes + i, text, size) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t apply_all(void) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(&protocol, &length);
    uint32_t refused = 0;
    for (uint32_t offset = 0; offset < length;) {
        uint32_t size = records_check(bytes + offset, length - offset);
        JuiBytes record = {bytes + offset, size};
        refused += size == 0 || jui_engine_apply(&engine, record) != jui_apply_ok ? 1 : 0;
        offset += size == 0 ? length : size;
    }
    protocol_records_drained(&protocol, length);
    return refused;
}

static void open_with(const PackagesList *list, const char *jsonl) {
    (void)packages_protocol(list, &linked);
    protocol_open(&protocol, &linked.config);
    jui_engine_init(&engine);
    records_writer_open(&errors, error_storage, sizeof error_storage, 0);
    uint32_t length = (uint32_t)strlen(jsonl);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)jsonl, length);
    protocol_finish(&protocol);
    (void)fed;
}

static void catalogs_are_found_by_name(ctest_t *test) {
    JuiBytes basic = {(const uint8_t *)jui_basic_catalog_id, (uint32_t)strlen(jui_basic_catalog_id)};
    JuiBytes other = {(const uint8_t *)other_id, (uint32_t)strlen(other_id)};
    JuiBytes extra = {(const uint8_t *)extra_id, (uint32_t)strlen(extra_id)};
    CHECK(test, packages_find(&packages_of_app, basic) == &app_entries[0]);
    CHECK(test, packages_find(&packages_of_app, other) == NULL);
    CHECK(test, packages_find(&packages_of_app, extra) == NULL);
    CHECK(test, packages_find(&with_extra, extra) == &app_entries[1]);
}

static void protocol_lists_the_linked_catalogs(ctest_t *test) {
    CHECK(test, packages_protocol(&with_extra, &linked));
    CHECK_EQ_U64(test, linked.config.catalog_count, 2);
    CHECK(test, linked.linked[0] == &protocol_catalog_basic);
    CHECK_EQ_STR(test, linked.names[jui_basic_text_field], "TextField");
    CHECK_EQ_STR(test, linked.names[jui_basic_kind_count], "Extra");
    CHECK(test, linked.linked[1] == &linked.catalogs[1]);
    CHECK_EQ_STR(test, linked.catalogs[1].catalog_id, extra_id);
    CHECK(test, !packages_protocol(&oversized, &linked));
    CHECK_EQ_U64(test, linked.config.catalog_count, 0);
    CHECK(test, !packages_protocol(&nameless, &linked));
    CHECK_EQ_U64(test, linked.config.catalog_count, 0);
}

static void protocol_refuses_unknown_catalogs(ctest_t *test) {
    open_with(&packages_of_app, other_surface);
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&protocol, &length);
    CHECK(test, contains(json, length, "\"code\":\"CATALOG_NOT_FOUND\""));
    protocol_json_drained(&protocol, length);
    CHECK_EQ_U64(test, apply_all(), 0);
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, packages_settle(&engine, &packages_of_app, &errors, &name), packages_idle);
}

static void unlinked_catalog_is_refused(ctest_t *test) {
    open_with(&with_other, other_surface);
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&protocol, &length);
    CHECK_EQ_U64(test, length, 0);
    CHECK_EQ_U64(test, apply_all(), 0);
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, packages_settle(&engine, &packages_of_app, &errors, &name), packages_refused);
    CHECK_EQ_MEM(test, name.bytes, name.length, other_id, strlen(other_id));
    CHECK_EQ_U64(test, packages_settle(&engine, &packages_of_app, &errors, &name), packages_idle);
    CHECK_EQ_U64(test, protocol_receive(&protocol, error_storage, errors.used), errors.used);
    json = protocol_json(&protocol, &length);
    CHECK(test, contains(json, length, "{\"version\":\"1.0\",\"error\":{\"code\":\"CATALOG_NOT_FOUND\""));
    CHECK(test, contains(json, length, "Catalog not linked into this app: https://example.org/other"));
}

static void linked_package_is_registered(ctest_t *test) {
    open_with(&with_extra, extra_surface);
    uint32_t length = 0;
    (void)protocol_json(&protocol, &length);
    CHECK_EQ_U64(test, length, 0);
    CHECK_EQ_U64(test, apply_all(), 0);
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, packages_settle(&engine, &with_extra, &errors, &name), packages_registered);
    CHECK_EQ_MEM(test, name.bytes, name.length, extra_id, strlen(extra_id));
    CHECK_EQ_U64(test, errors.used, 0);
}

static PackagesVerdict settle_hashed(const PackagesList *list) {
    open_with(list, extra_surface);
    uint32_t length = 0;
    (void)protocol_json(&protocol, &length);
    (void)apply_all();
    JuiBytes name = {0, 0};
    return packages_settle(&engine, list, &errors, &name);
}

static void package_binds_through_its_catalog_table(ctest_t *test) {
    CHECK(test, packages_protocol(&with_table, &linked));
    CHECK(test, linked.linked[0] == &extra_table);
    CHECK_EQ_U64(test, settle_hashed(&with_table), packages_registered);
    CHECK_EQ_U64(test, errors.used, 0);
    CHECK(test, settle_hashed(&without_table) != packages_registered);
}

static void basic_surface_wants_nothing(ctest_t *test) {
    open_with(&packages_of_app, basic_surface);
    uint32_t length = 0;
    (void)protocol_json(&protocol, &length);
    CHECK_EQ_U64(test, length, 0);
    CHECK_EQ_U64(test, apply_all(), 0);
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, packages_settle(&engine, &packages_of_app, &errors, &name), packages_idle);
}

static void full_error_writer_is_reported(ctest_t *test) {
    open_with(&with_other, other_surface);
    CHECK_EQ_U64(test, apply_all(), 0);
    records_writer_open(&errors, error_storage, records_header_bytes, 0);
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, packages_settle(&engine, &packages_of_app, &errors, &name), packages_unsent);
}

static void a_recording_without_the_regex_is_played_without_it(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, packages_bind(&engine, &packages_of_app, 0), 0);
    CHECK(test, jui_eval_regex_here());
    CHECK_EQ_U64(test, packages_bind(&engine, &packages_of_app, jui_eval_no_regex), 0);
    CHECK(test, !jui_eval_regex_here());
    CHECK_EQ_U64(test, packages_bind(&engine, &packages_of_app, 0), 0);
    CHECK(test, jui_eval_regex_here());
}

CTEST_SUITE("packages", {"a_recording_without_the_regex_is_played_without_it", a_recording_without_the_regex_is_played_without_it},
            {"catalogs_are_found_by_name", catalogs_are_found_by_name},
            {"protocol_lists_the_linked_catalogs", protocol_lists_the_linked_catalogs},
            {"protocol_refuses_unknown_catalogs", protocol_refuses_unknown_catalogs},
            {"unlinked_catalog_is_refused", unlinked_catalog_is_refused}, {"linked_package_is_registered", linked_package_is_registered},
            {"package_binds_through_its_catalog_table", package_binds_through_its_catalog_table},
            {"basic_surface_wants_nothing", basic_surface_wants_nothing}, {"full_error_writer_is_reported", full_error_writer_is_reported})
