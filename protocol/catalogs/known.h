#ifndef JUI_PROTOCOL_CATALOGS_KNOWN_H
#define JUI_PROTOCOL_CATALOGS_KNOWN_H

#include <stdint.h>

#include "protocol/catalogs/catalogs.h"

extern const ProtocolCatalog *const protocol_catalog_known[];
extern const uint32_t protocol_catalog_known_count;

const ProtocolCatalog *protocol_catalog_find(const char *catalog_id);

#endif
