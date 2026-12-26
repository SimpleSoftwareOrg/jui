#include <string.h>

#include "protocol/src/answer.h"

#define WORK "io.github.simplesoftwareorg.jui.work.v1"
#define CODE "io.github.simplesoftwareorg.jui.code.v1"
#define TRACK "io.github.simplesoftwareorg.jui.track.v1"
#define MARK "io.github.simplesoftwareorg.jui.mark.v1"

typedef struct {
    const char *catalog;
    const char *type;
} UndrawnType;

static const UndrawnType undrawn_types[] = {
    {WORK, "StateRow"},

    {WORK, "Badge"},

    {WORK, "PaceBar"},

    {WORK, "Sparkline"},

    {WORK, "TreeList"},

    {WORK, "Palette"},

    {WORK, "MoveList"},

    {CODE, "DiffView"},

    {TRACK, "Spans"},

    {TRACK, "StepMap"},

    {MARK, "MarkLayer"},

    {MARK, "Compare"},
};

bool type_is_undrawn(const char *catalog, const char *type) {
    for (uint32_t i = 0; i < sizeof undrawn_types / sizeof undrawn_types[0]; i++) {
        if (strcmp(undrawn_types[i].type, type) == 0 && strcmp(undrawn_types[i].catalog, catalog) == 0) {
            return true;
        }
    }
    return false;
}
