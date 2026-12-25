#include <stddef.h>

#include "core/components/basic/basic.h"
#include "packages/nav/nav.h"
#include "platform/native/apps/apps.h"
#include "platform/native/packages/packages.h"
#include "protocol/catalogs/catalogs.h"

static const PackagesEntry gallery_entries[] = {
    {jui_basic_catalog_id, 0, NULL, jui_basic_kind_count, 0},
    {NULL, &nav_descriptor, NULL, apps_nav_types, &protocol_catalog_nav},
};

const PackagesList packages_of_app = {gallery_entries, sizeof gallery_entries / sizeof gallery_entries[0]};
