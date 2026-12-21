#include "platform/linux/wayland/open/xkb_open.h"

#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

#include "platform/linux/wayland/src/xkb.h"

static void *library;

static xkb_any_function find(const char *name) {
    void *found = dlsym(library, name);
    xkb_any_function entry = NULL;
    memcpy(&entry, &found, sizeof entry);
    return entry;
}

bool xkb_open(void) {
    if (library == NULL) {
        library = dlopen("libxkbcommon.so.0", RTLD_NOW | RTLD_LOCAL);
    }
    return library != NULL && xkb_fill(find);
}
