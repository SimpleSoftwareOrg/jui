#include <string.h>

#include "protocol/src/answer.h"

static const char undrawn_prefix[] = "io.github.simplesoftwareorg.jui.";
static const char undrawn_entries[] =
    "work.v1\0StateRow\0Badge\0PaceBar\0Sparkline\0TreeList\0Palette\0MoveList\0\0"
    "code.v1\0DiffView\0\0"
    "track.v1\0Spans\0StepMap\0\0"
    "mark.v1\0MarkLayer\0Compare\0\0";

bool type_is_undrawn(const char *catalog, const char *type) {
    size_t prefix_length = sizeof undrawn_prefix - 1;
    if (strlen(catalog) <= prefix_length || memcmp(catalog, undrawn_prefix, prefix_length) != 0) {
        return false;
    }
    const char *rest = catalog + prefix_length;
    for (const char *cursor = undrawn_entries; cursor[0] != 0; cursor++) {
        bool matched = strcmp(rest, cursor) == 0;
        cursor += strlen(cursor) + 1;
        for (; cursor[0] != 0; cursor += strlen(cursor) + 1) {
            if (matched && strcmp(cursor, type) == 0) {
                return true;
            }
        }
    }
    return false;
}
