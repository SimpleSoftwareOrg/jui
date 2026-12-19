#include "packages/nav/nav.h"
#include "platform/native/apps/apps.h"
#include "protocol/catalogs/catalogs.h"

static const PackagesEntry gallery_entries[] = {
    {jui_basic_catalog_id, 0, apps_basic_names, jui_basic_kind_count, 0},
    {apps_nav_id, &nav_descriptor, apps_nav_names, apps_nav_types, &protocol_catalog_nav},
};

const PackagesList packages_of_app = {gallery_entries, sizeof gallery_entries / sizeof gallery_entries[0]};
