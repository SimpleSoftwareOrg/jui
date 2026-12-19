#ifndef JUI_PLATFORM_NATIVE_PACKAGES_PACKAGES_H
#define JUI_PLATFORM_NATIVE_PACKAGES_PACKAGES_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "protocol/protocol.h"
#include "records/records.h"

enum packages_limits { packages_name_cap = 256 };

typedef enum {
    packages_idle,
    packages_registered,
    packages_refused,
    packages_unsent
} PackagesVerdict;

typedef struct {
    const char *catalog_id;
    const SdkPackage *package;
    const char *const *type_names;
    uint32_t type_count;
    const ProtocolCatalog *catalog;
} PackagesEntry;

typedef struct {
    const PackagesEntry *entries;
    uint32_t count;
} PackagesList;

typedef struct {
    ProtocolCatalog catalogs[records_cap_catalog];
    const ProtocolCatalog *linked[records_cap_catalog];
    const char *names[packages_name_cap];
    ProtocolConfig config;
} PackagesProtocol;

extern const PackagesList packages_of_app;

const PackagesEntry *packages_find(const PackagesList *list, JuiBytes name);
bool packages_protocol(const PackagesList *list, PackagesProtocol *out);
PackagesVerdict packages_settle(JuiEngine *engine, const PackagesList *list, RecordsWriter *errors, JuiBytes *name);
uint32_t packages_bind(JuiEngine *engine, const PackagesList *list, uint32_t mask);

#endif
