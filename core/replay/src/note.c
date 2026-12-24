#include <string.h>

#include "core/replay/replay.h"

static bool note_commit(JuiReplay *replay, JuiBytes record) {
    RecordsCommit commit;
    memcpy(&commit, record.bytes, sizeof commit);
    replay->pending.message = commit.message;
    bool noted = jui_replay_note_message(replay, &replay->pending);
    replay->pending.count = 0;
    return noted;
}

static void note_catalog(JuiReplay *replay, JuiBytes record) {
    RecordsCatalog catalog;
    memcpy(&catalog, record.bytes, sizeof catalog);
    jui_replay_set_catalog(replay, catalog.catalog, catalog.catalog_hash);
}

static bool note_protocol(JuiReplay *replay, const RecordsHeader *header, JuiBytes record) {
    replay->pending.first = replay->pending.count == 0 ? header->sequence : replay->pending.first;
    replay->pending.count++;
    if (header->kind == records_kind_surface_create || header->kind == records_kind_surface_delete) {
        replay->boundaries |= jui_replay_boundary_surface;
    }
    if (header->kind == records_kind_catalog && record.length >= sizeof(RecordsCatalog)) {
        note_catalog(replay, record);
    }
    bool committed = header->kind == records_kind_commit && record.length >= sizeof(RecordsCommit);
    return !committed || note_commit(replay, record);
}

bool jui_replay_note_record(JuiReplay *replay, JuiBytes record) {
    if (record.length < records_header_bytes) {
        return false;
    }
    RecordsHeader header;
    memcpy(&header, record.bytes, sizeof header);
    bool input = header.kind >= records_kind_pointer && header.kind != records_kind_log_append;
    bool noted = input ? jui_replay_note_input(replay, record) : note_protocol(replay, &header, record);
    replay->lost = replay->lost || !noted;
    return noted;
}

bool jui_replay_note_digest(JuiReplay *replay, uint64_t digest, bool acted) {
    replay->boundaries |= acted ? jui_replay_boundary_action : 0;
    uint32_t secret = replay->secret ? jui_replay_after_secret : 0;
    JuiReplayFrame frame = {digest, replay->boundaries | secret, 0};
    bool noted = jui_replay_note_frame(replay, &frame);
    replay->lost = replay->lost || !noted;
    replay->boundaries = 0;
    return noted;
}
