#include "internal.h"

#include <stddef.h>
#include <string.h>

enum { told_head = offsetof(JuiTold, text) };

void snapshot_notice(const JuiEngine *engine, JuiSnapshotState *state) {
    uint32_t flags = 0;
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        const JuiNotice *notice = &engine->notices[surface];
        flags |= ((uint32_t)notice->sent | (uint32_t)notice->refused << jui_surface_cap) << surface;
    }
    state->said = engine->surface < jui_surface_cap ? engine->notices[engine->surface].said : jui_said_nothing;
    state->say_next = engine->say_next;
    state->notice_flags = flags;
}

_Static_assert(2 * jui_surface_cap <= 32, "notice_flags holds two flags of every surface");

uint32_t snapshot_told_size(const JuiEngine *engine) {
    return engine->told.count == 0 ? 0 : told_head + engine->told.length;
}

void snapshot_told(Sink *sink, const JuiEngine *engine, uint32_t length) {
    jui_replay_put(sink->replay, &engine->told, length);
}

bool snapshot_told_fits(uint32_t length) {
    return length == 0 || (length >= told_head && length <= sizeof(JuiTold));
}

bool snapshot_told_restore(JuiEngine *engine, const uint8_t *bytes, uint32_t length) {
    engine->told = (JuiTold){0};
    memcpy(&engine->told, bytes, length);
    return length == 0 || engine->told.length == length - told_head;
}
