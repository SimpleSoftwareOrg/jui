#include "packages.h"

#include <string.h>

#include "packages/nav/nav.h"

static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";

static const SdkPackage *native_package(JuiBytes name) {
    bool nav = name.length == sizeof nav_id - 1 && memcmp(name.bytes, nav_id, name.length) == 0;
    return nav ? nav_package() : 0;
}

void packages_load(JuiEngine *engine) {
    JuiBytes name = {0, 0};
    for (uint32_t slot = jui_engine_wanted_catalog(engine, &name); slot != RECORDS_NONE; slot = jui_engine_wanted_catalog(engine, &name)) {
        const SdkPackage *package = native_package(name);
        JuiPackageStatus status = package != 0 ? jui_engine_register(engine, package) : jui_package_ok;
        (void)status;
    }
}
