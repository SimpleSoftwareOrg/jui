#include <string.h>

#include "core/sdk/sdk.h"
#include "core/snapshot/snapshot.h"
#include "platform/native/replay/src/internal.h"

struct replay_state {
    const PackagesList *list;
    DriverTheme theme;
    uint32_t replayed_after;
    JuiReplayHeader header;
    JuiSnapshotState state;
};

static struct replay_state chosen;

bool replay_start(const PackagesList *list, DriverTheme theme) {
    chosen.list = list;
    chosen.theme = theme;
    return driver_start(list, theme);
}

static void apply_range(uint32_t low, uint32_t high) {
    JuiBytes records = session_records();
    uint32_t offset = 0;
    for (uint32_t size = records_check(records.bytes, records.length); size > 0; size = records_check(records.bytes + offset, records.length - offset)) {
        RecordsHeader header;
        memcpy(&header, records.bytes + offset, sizeof header);
        if (header.sequence >= low && header.sequence <= high) {
            (void)driver_records(records.bytes + offset, size);
        }
        offset += size;
    }
}

static void apply_message(const JuiReplayEntry *entry) {
    JuiReplayMessage message;
    memcpy(&message, entry->bytes.bytes, sizeof message);
    uint32_t low = message.first > chosen.replayed_after ? message.first : chosen.replayed_after + 1;
    if (message.count > 0) {
        apply_range(low, message.first + message.count - 1);
    }
}

static bool same_frame(const JuiReplayEntry *entry, ReplayVerdict *verdict) {
    JuiReplayFrame frame;
    memcpy(&frame, entry->bytes.bytes, sizeof frame);
    driver_frame();
    verdict->frames++;
    verdict->expected = frame.digest;
    verdict->found = driver_digest();
    bool same = verdict->found == verdict->expected;
    bool after = !same && (frame.boundaries & jui_replay_after_secret) != 0;
    verdict->after_secret += after ? 1 : 0;
    return same || after;
}

static bool step(const JuiReplayEntry *entry, ReplayVerdict *verdict) {
    driver_snapshot_passed(entry);
    if (entry->kind == jui_replay_input) {
        (void)driver_records(entry->bytes.bytes, entry->bytes.length);
    } else if (entry->kind == jui_replay_message && entry->bytes.length >= sizeof(JuiReplayMessage)) {
        apply_message(entry);
    } else if (entry->kind == jui_replay_package && entry->bytes.length >= sizeof(JuiReplayPackages)) {
        JuiReplayPackages packages;
        memcpy(&packages, entry->bytes.bytes, sizeof packages);
        driver_bind(packages.bound);
    } else if (entry->kind == jui_replay_frame && entry->bytes.length >= sizeof(JuiReplayFrame)) {
        return same_frame(entry, verdict);
    }
    return true;
}

static ReplayStatus restore(JuiBytes log, uint32_t *offset) {
    JuiSnapshotStatus found = jui_snapshot_find(log, offset, &chosen.state);
    if (found != jui_snapshot_ok) {
        return found == jui_snapshot_layout ? replay_other_layout : replay_no_snapshot;
    }
    apply_range(0, chosen.state.sequence);
    chosen.replayed_after = chosen.state.sequence;
    JuiReplayEntry entry;
    bool applied = jui_replay_next(log, offset, &entry);
    while (applied && entry.kind == jui_replay_snapshot) {
        applied = driver_snapshot(&entry) && jui_replay_next(log, offset, &entry);
    }
    applied = applied && driver_snapshot(&entry);
    driver_bind(chosen.state.packages);
    return applied ? replay_same : replay_no_snapshot;
}

static uint32_t opening(JuiBytes log, const JuiReplayHeader *header, uint32_t *offset) {
    if (header->build != (uint64_t)(records_layout_hash ^ sdk_abi_hash)) {
        return replay_other_build;
    }
    if (header->fonts[driver_font_system_slot] != 0) {
        return replay_system_font;
    }
    chosen.replayed_after = 0;
    if (!driver_start(chosen.list, chosen.theme)) {
        return replay_unreadable;
    }
    driver_bind(0);
    return header->dropped > 0 ? (uint32_t)restore(log, offset) : (uint32_t)replay_same;
}

ReplayVerdict replay_check(JuiBytes log, JuiBytes session) {
    ReplayVerdict verdict = {replay_unreadable, 0, 0, 0, 0, 0};
    JuiReplayHeader *header = &chosen.header;
    if (!jui_replay_header(log, header)) {
        return verdict;
    }
    if (!session_produce(chosen.list, session)) {
        verdict.status = replay_session_refused;
        return verdict;
    }
    uint32_t offset = 0;
    verdict.status = opening(log, header, &offset);
    verdict.from_snapshot = header->dropped > 0 ? 1u : 0u;
    JuiReplayEntry entry;
    bool same = verdict.status == replay_same;
    while (same && jui_replay_next(log, &offset, &entry)) {
        same = step(&entry, &verdict);
    }
    uint32_t reached = verdict.after_secret > 0 ? replay_after_secret : replay_same;
    verdict.status = verdict.status == replay_same ? (same ? reached : (uint32_t)replay_diverged) : verdict.status;
    return verdict;
}
