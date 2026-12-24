#include "catalog.h"
#include "diff_view.h"
#include "packages/code/code.h"

static const SdkComponent code_components[code_kind_count] = {
    [code_diff_view] = {code_diff_view_constrain, code_diff_view_measure, code_diff_view_paint, code_diff_view_event, code_diff_view_writes},
};

const SdkPackage code_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = code_catalog_hash, .component_count = code_kind_count, .components = code_components};

const SdkPackage *code_package(void) {
    return &code_descriptor;
}
