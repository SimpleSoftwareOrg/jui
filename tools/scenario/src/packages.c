#include "packages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packages/chart/chart.h"
#include "packages/code/code.h"
#include "packages/display/display.h"
#include "packages/dock/dock.h"
#include "packages/edit/edit.h"
#include "packages/log/log.h"
#include "packages/mark/mark.h"
#include "packages/form/form.h"
#include "packages/nav/nav.h"
#include "packages/overlay/overlay.h"
#include "packages/pos/pos.h"
#include "packages/table/table.h"
#include "packages/track/track.h"
#include "packages/work/work.h"
#include "protocol/catalogs/catalogs.h"

typedef struct {
    const char *name;
    const SdkPackage *(*package)(void);
} NativePackage;

static const NativePackage natives[] = {
    {"io.github.simplesoftwareorg.jui.nav.v1", nav_package},
    {"io.github.simplesoftwareorg.jui.overlay.v1", overlay_package},
    {"io.github.simplesoftwareorg.jui.table.v1", table_package},
    {"io.github.simplesoftwareorg.jui.form.v1", form_package},
    {"io.github.simplesoftwareorg.jui.display.v1", display_package},
    {"io.github.simplesoftwareorg.jui.pos.v1", pos_package},
    {"io.github.simplesoftwareorg.jui.chart.v1", chart_package},
    {"io.github.simplesoftwareorg.jui.edit.v1", edit_package},
    {"io.github.simplesoftwareorg.jui.log.v1", log_package},
    {"io.github.simplesoftwareorg.jui.dock.v1", dock_package},
    {"io.github.simplesoftwareorg.jui.work.v1", work_package},
    {"io.github.simplesoftwareorg.jui.code.v1", code_package},
    {"io.github.simplesoftwareorg.jui.track.v1", track_package},
    {"io.github.simplesoftwareorg.jui.mark.v1", mark_package},
};

static const SdkPackage *native_package(JuiBytes name) {
    for (uint32_t i = 0; i < sizeof natives / sizeof natives[0]; i++) {
        if (name.length == strlen(natives[i].name) && memcmp(name.bytes, natives[i].name, name.length) == 0) {
            return natives[i].package();
        }
    }
    return 0;
}

static void refuse(const uint8_t *name, uint32_t length) {
    int written = fprintf(stderr, "runner: built from another version of the catalog %.*s than this tree has; rebuild the runner\n",
                          (int)length, (const char *)name);
    (void)written;
    exit(EXIT_FAILURE);
}

static void check_basic(const JuiEngine *engine) {
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bool basic = engine->catalog_name_length[slot] > 0 && engine->catalog_of[slot] == jui_catalog_basic;
        if (basic && engine->catalog_hash[slot] != (uint32_t)protocol_catalog_basic.hash) {
            refuse(engine->catalog_name[slot], engine->catalog_name_length[slot]);
        }
    }
}

uint32_t packages_load(JuiEngine *engine) {
    check_basic(engine);
    JuiBytes name = {0, 0};
    uint32_t loaded = 0;
    for (uint32_t slot = jui_engine_wanted_catalog(engine, &name); slot != RECORDS_NONE; slot = jui_engine_wanted_catalog(engine, &name)) {
        const SdkPackage *package = native_package(name);
        if (package == 0) {
            continue;
        }
        if (jui_engine_register(engine, package) != jui_package_ok) {
            refuse(name.bytes, name.length);
        }
        loaded++;
    }
    return loaded;
}

void packages_bind(JuiEngine *engine, uint32_t bound) {
    jui_eval_regex_set((bound & jui_eval_no_regex) != 0 ? 0 : regex_package());
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        JuiBytes name = {engine->catalog_name[slot], engine->catalog_name_length[slot]};
        const SdkPackage *package = (bound >> slot & 1) != 0 && engine->packages[slot] == 0 ? native_package(name) : 0;
        JuiPackageStatus status = package != 0 ? jui_engine_register(engine, package) : jui_package_ok;
        (void)status;
    }
}
