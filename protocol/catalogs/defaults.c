#include "protocol/catalogs/catalogs.h"

const ProtocolCatalog *const protocol_catalog_defaults[] = {&protocol_catalog_basic};
const uint32_t protocol_catalog_default_count = sizeof protocol_catalog_defaults / sizeof protocol_catalog_defaults[0];
