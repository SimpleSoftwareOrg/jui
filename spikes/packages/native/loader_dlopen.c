#include "loader.h"

#include <dlfcn.h>
#include <stdio.h>

#include "core.h"
#include "heap.h"

enum {
    path_cap = 4096
};

typedef const SdkPackage *(*PackageEntry)(void);

static const char *const package_names[core_slot_cap] = {"basic", "chart", "", ""};

static uint32_t open_package(const char *directory, uint32_t slot) {
    char path[path_cap];
    char entry_name[64];
    if (snprintf(path, sizeof path, "%s/libjui_%s.so", directory, package_names[slot]) >= (int)sizeof path ||
        snprintf(entry_name, sizeof entry_name, "%s_package", package_names[slot]) >= (int)sizeof entry_name) {
        return core_register_slot;
    }
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle == 0) {
        return core_register_bounds;
    }
    PackageEntry entry = (PackageEntry)dlsym(handle, entry_name);
    return entry == 0 ? core_register_bounds : core_register(slot, entry());
}

LoadResult loader_load(const char *directory, uint32_t slot) {
    if (slot >= core_package_chart + 1) {
        return (LoadResult){core_register_slot, 0};
    }
    uint64_t before = heap_in_use();
    uint32_t status = open_package(directory, slot);
    return (LoadResult){status, heap_in_use() - before};
}
