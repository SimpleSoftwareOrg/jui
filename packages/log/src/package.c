#include "parts.h"

static const SdkComponent log_components[log_kind_count] = {
    [log_log_view] = {log_view_constrain, log_view_measure, log_view_paint, log_view_event, 0},
};

const SdkPackage log_descriptor = {.abi_hash = sdk_abi_hash,
                                   .catalog_hash = log_catalog_hash,
                                   .component_count = log_kind_count,
                                   .components = log_components};

const SdkPackage *log_package(void) {
    return &log_descriptor;
}
