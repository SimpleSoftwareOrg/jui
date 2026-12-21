#define _GNU_SOURCE 1

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "platform/linux/app/src/app.h"
#include "core/host/fonts.h"
#include "theme/theme_axes.h"

static const char *const prefixes[app_font_files] = {
    "noto-sans-regular-latin-", "noto-sans-regular-cyrillic-", "noto-sans-regular-greek-", "noto-sans-semibold-latin-",
    "noto-sans-semibold-cyrillic-", "noto-sans-semibold-greek-", "roboto-regular-latin-", "roboto-regular-cyrillic-",
    "roboto-regular-greek-", "roboto-medium-latin-", "roboto-medium-cyrillic-", "roboto-medium-greek-", "icons-material-",
};

static char directory[PATH_MAX];
static char executable[PATH_MAX];
static char file_path[PATH_MAX];

static bool default_directory(void) {
    ssize_t length = readlink("/proc/self/exe", executable, sizeof executable - 1);
    if (length <= 0) {
        return false;
    }
    executable[length] = 0;
    char *slash = strrchr(executable, '/');
    if (slash != NULL) {
        *slash = 0;
    }
    return snprintf(directory, sizeof directory, "%s/fonts", executable) < (int)sizeof directory;
}

struct app_mapped app_map_path(const char *path) {
    struct app_mapped mapped = {NULL, 0};
    struct stat facts;
    int file = open(path, O_RDONLY | O_CLOEXEC);
    if (file < 0) {
        return mapped;
    }
    if (fstat(file, &facts) == 0 && facts.st_size > 0 && facts.st_size < INT32_MAX) {
        void *bytes = mmap(NULL, (size_t)facts.st_size, PROT_READ, MAP_PRIVATE, file, 0);
        mapped = bytes == MAP_FAILED ? mapped : (struct app_mapped){bytes, (uint32_t)facts.st_size};
    }
    close(file);
    return mapped;
}

static struct app_mapped map_file(const char *name) {
    int written = snprintf(file_path, sizeof file_path, "%s/%s", directory, name);
    return written > 0 && written < (int)sizeof file_path ? app_map_path(file_path) : (struct app_mapped){NULL, 0};
}

static void map_entry(struct app_state *app, const char *name) {
    for (uint32_t file = 0; file < app_font_files; file++) {
        bool named = strncmp(name, prefixes[file], strlen(prefixes[file])) == 0 && strstr(name, ".ttf") != NULL;
        if (named && app->files[file].bytes == NULL) {
            app->files[file] = map_file(name);
        }
    }
}

static bool map_all(struct app_state *app) {
    DIR *listing = opendir(directory);
    if (listing == NULL) {
        return false;
    }
    for (struct dirent *entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        map_entry(app, entry->d_name);
    }
    closedir(listing);
    return true;
}

static bool wanted(uint32_t file, uint32_t theme) {
    uint32_t first = theme == JUI_THEME_ID_MATERIAL ? jui_font_roboto_regular : jui_font_noto_regular;
    return file == jui_font_icons || (file >= first && file < first + jui_font_roboto_regular);
}

bool app_fonts_load(struct app_state *app) {
    bool named = app->options.fonts != NULL ? snprintf(directory, sizeof directory, "%s", app->options.fonts) < (int)sizeof directory : default_directory();
    if (!named || !map_all(app)) {
        fprintf(stderr, "jui: no font directory %s (--fonts)\n", directory);
        return false;
    }
    uint32_t given = 0;
    for (uint32_t file = 0; file < app_font_files; file++) {
        struct app_mapped mapped = app->files[file];
        bool handed = wanted(file, app->options.theme) && mapped.bytes != NULL && client_font(file, mapped.bytes, mapped.size);
        given += handed ? 1u : 0u;
    }
    fprintf(stderr, "jui: %u font files from %s\n", given, directory);
    return given > 0;
}
