#include "ctest/ctest.h"
#include "core/sdk/sdk.h"

static SdkSize fixed_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(sdk_width(max) / 2, 20);
}

static const SdkComponent test_components[] = {
    {0, fixed_measure, 0, 0, 0},
};

static const SdkPackage test_package = {.catalog_hash = 7, .component_count = 1, .components = test_components};

static void size_packs_width_and_height(ctest_t *test) {
    SdkSize size = sdk_size(1920, 1080);
    CHECK_EQ_U64(test, sdk_width(size), 1920);
    CHECK_EQ_U64(test, sdk_height(size), 1080);
}

static void point_packs_left_and_top(ctest_t *test) {
    SdkPoint point = sdk_point(65535, 0);
    CHECK_EQ_U64(test, sdk_left(point), 65535);
    CHECK_EQ_U64(test, sdk_top(point), 0);
}

static void height_is_cut_to_sixteen_bits(ctest_t *test) {
    CHECK_EQ_U64(test, sdk_height(sdk_size(1, 65536 + 5)), 5);
    CHECK_EQ_U64(test, sdk_width(sdk_size(1, 65536 + 5)), 1);
}

static void package_descriptor_calls_through_table(ctest_t *test) {
    SdkSize size = test_package.components[0].measure(3, sdk_size(200, 100));
    CHECK_EQ_U64(test, sdk_width(size), 100);
    CHECK_EQ_U64(test, test_package.component_count, 1);
}

static void abi_hash_is_set(ctest_t *test) {
    CHECK(test, sdk_abi_hash != 0);
    CHECK_EQ_U64(test, sdk_abi_version, 1);
    CHECK(test, sdk_token_count > sdk_token_color_selection);
    CHECK(test, sdk_slot_weight < sdk_slot_count);
}

CTEST_SUITE("sdk",
            { "size_packs_width_and_height", size_packs_width_and_height },
            { "point_packs_left_and_top", point_packs_left_and_top },
            { "height_is_cut_to_sixteen_bits", height_is_cut_to_sixteen_bits },
            { "package_descriptor_calls_through_table", package_descriptor_calls_through_table },
            { "abi_hash_is_set", abi_hash_is_set })
