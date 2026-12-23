#include "core/components/basic/basic.h"
#include "core/log/log.h"
#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "records/records.h"
#include "theme/theme_axes.h"

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",
};

static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}};
static const PackagesList app_list = {app_entries, 1};
static const DriverTheme light = {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};

static void default_log_profile_keeps_base_build_id(ctest_t *test) {
    CHECK_EQ_U64(test, jui_log_cap, 1);
    CHECK_EQ_U64(test, jui_log_text_bytes, 8192);
    CHECK_EQ_U64(test, jui_log_line_cap, 256);
    CHECK_EQ_U64(test, jui_log_line_bytes, 256);
    CHECK(test, driver_start(&app_list, light));
    CHECK_EQ_U64(test, driver_replay()->header.build, records_layout_hash ^ sdk_abi_hash);
}

CTEST_SUITE("log_profile", {"default_log_profile_keeps_base_build_id", default_log_profile_keeps_base_build_id})
