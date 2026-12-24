#include <string.h>

#include "runner.h"

enum {
    images_cap = 16
};

static FILE *found_file;
static FILE *found_echo;
static const char *found_directory;
static uint32_t found_images;
static bool found_failed;

bool runner_found_open(const char *directory) {
    static char path[path_capacity];
    int written = snprintf(path, sizeof path, "%s/invariants.txt", directory);
    found_file = written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
    found_directory = directory;
    found_images = 0;
    found_failed = found_file == 0;
    return found_file != 0;
}

static bool image_of(const JuiEngine *engine, uint32_t frame) {
    static char path[path_capacity];
    if (found_images >= images_cap) {
        return false;
    }
    found_images++;
    int written = snprintf(path, sizeof path, "%s/invariant-%u.ppm", found_directory, frame);
    return written > 0 && (size_t)written < sizeof path && runner_raster(engine, path);
}

void runner_found_echo(FILE *stream) {
    found_echo = stream;
}

static bool found_line(FILE *stream, const Invariants *checks, const InvariantFound *found, bool image) {
    return fprintf(stream, "found %s %u %u %u %u %u %u\n", found->rule, found->slot, found->item, checks->frames,
                   checks->cause, found->detail, image ? 1u : 0u) > 0;
}

static bool pictured(const Invariants *checks) {
    for (uint32_t i = 0; i < checks->found_count; i++) {
        if (strcmp(checks->found[i].rule, "told") != 0) {
            return true;
        }
    }
    return false;
}

void runner_found(const Invariants *checks, const JuiEngine *engine) {
    if (found_file == 0) {
        return;
    }
    bool image = pictured(checks) && image_of(engine, checks->frames);
    for (uint32_t i = 0; i < checks->found_count; i++) {
        found_failed |= !found_line(found_file, checks, &checks->found[i], image);
        found_failed |= found_echo != 0 && !found_line(found_echo, checks, &checks->found[i], image);
    }
}

bool runner_found_close(void) {
    bool closed = found_file != 0 && fclose(found_file) == 0;
    found_file = 0;
    return closed && !found_failed;
}
