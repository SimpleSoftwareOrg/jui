#include "protocol/catalogs/known.h"

#include <stddef.h>
#include <string.h>

const ProtocolCatalog *const protocol_catalog_known[] = {&protocol_catalog_basic, &protocol_catalog_nav, &protocol_catalog_overlay,
                                                         &protocol_catalog_table, &protocol_catalog_form,
                                                         &protocol_catalog_display, &protocol_catalog_pos, &protocol_catalog_chart, &protocol_catalog_edit,
                                                         &protocol_catalog_log, &protocol_catalog_dock,
                                                         &protocol_catalog_work, &protocol_catalog_code, &protocol_catalog_track, &protocol_catalog_mark};
const uint32_t protocol_catalog_known_count = sizeof protocol_catalog_known / sizeof protocol_catalog_known[0];

const ProtocolCatalog *protocol_catalog_find(const char *catalog_id) {
    for (uint32_t i = 0; i < protocol_catalog_known_count; i++) {
        if (strcmp(protocol_catalog_known[i]->catalog_id, catalog_id) == 0) {
            return protocol_catalog_known[i];
        }
    }
    return NULL;
}
