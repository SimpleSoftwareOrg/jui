#include <string.h>

#include "packages.h"
#include "core/replay/replay.h"
#include "core/host/host.h"
#include "core/snapshot/snapshot.h"
#include "runner.h"
#include "tools/scenario/fonts/fonts.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    plain_scale = 100
};

static JuiEngine engine;
static Invariants checks;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint32_t twin_refused;
static uint32_t unrecorded;
static bool unsettled;
static bool late;

JuiEngine *session_engine(void) {
    return &engine;
}

static Theme chosen;

static uint32_t motion = records_motion_reduced;

bool session_theme(const Theme *theme) {
    bool plain = jui_host_preferences(theme->mode, 0, motion, plain_scale);
    return plain && jui_host_theme(theme->theme, theme->mode, theme->density);
}

void session_start(const Theme *theme) {
    chosen = *theme;
    jui_engine_init(&engine);
    engine.preferences_record.motion = motion;
    runner_saved_reset();
    jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash);
    scenario_fonts_note(&replay, theme->theme);
    invariants_start(&checks, 0);
    unrecorded = 0;
    late = false;
}

void session_options(uint32_t options) {
    bool sparse = (options & option_checks_only) != 0;
    checks.options = (options & option_check_mask) | (sparse ? invariant_sparse : 0);
    late = (options & option_packages_late) != 0;
    motion = (options & option_full_motion) != 0 ? records_motion_full : records_motion_reduced;
    engine.preferences_record.motion = motion;
    (void)session_theme(&chosen);
}

static void load_packages(void) {
    if (!late && packages_load(&engine) > 0) {
        bool noted = jui_snapshot_note_packages(&engine, &replay);
        (void)noted;
    }
}

void session_packages(uint32_t bound) {
    if (bound == 0) {
        late = false;
        load_packages();
        return;
    }
    packages_bind(&engine, bound);
    bool noted = jui_snapshot_note_packages(&engine, &replay);
    (void)noted;
}

JuiApplyStatus session_apply(JuiBytes record) {
    invariants_note(&checks, record);
    unrecorded += jui_replay_note_record(&replay, record) ? 0 : 1;
    unsettled = true;
    return jui_engine_apply(&engine, record);
}

void session_frame(void) {
    load_packages();
    invariants_before_frame(&checks, &engine);
    jui_snapshot_frame(&engine, &replay);
    runner_saved_take(&engine);
    runner_timing_framed();
    unsettled = false;
    invariants_frame(&checks, &engine);
    if (runner_contrast(&checks, &engine) + runner_still(&checks, &engine) > 0) {
        runner_found(&checks, &engine);
    }
}

void session_last(void) {
    if (checks.jumps > 0) {
        session_frame();
    }
}

void session_settle(void) {
    if (unsettled) {
        session_frame();
    }
}

static uint32_t read_word(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, sizeof word);
    return word;
}

typedef struct {
    uint32_t low;
    uint32_t high;
    bool protocol;
} Wanted;

static bool wanted(const Wanted *range, const RecordsHeader *header) {
    bool kind = !range->protocol || header->kind < records_kind_pointer || header->kind == records_kind_log_append;
    return kind && header->sequence >= range->low && header->sequence <= range->high;
}

static void apply_batch_part(JuiBytes batch, const Wanted *range) {
    uint32_t offset = 0;
    while (offset + records_header_bytes <= batch.length) {
        RecordsHeader header;
        memcpy(&header, batch.bytes + offset, sizeof header);
        if (header.length < records_header_bytes || header.length > batch.length - offset) {
            return;
        }
        JuiBytes record = {batch.bytes + offset, header.length};
        if (wanted(range, &header) && jui_engine_apply(&twin, record) != jui_apply_ok) {
            twin_refused++;
        }
        offset += header.length;
    }
}

static void apply_steps(JuiBytes steps, const Wanted *range) {
    uint32_t offset = 0;
    while (offset + step_header_bytes <= steps.length) {
        uint32_t tag = read_word(steps.bytes + offset);
        uint32_t size = read_word(steps.bytes + offset + sizeof(uint32_t));
        offset += step_header_bytes;
        if (size > steps.length - offset) {
            return;
        }
        JuiBytes payload = {steps.bytes + offset, size};
        if (tag == step_records || tag == step_burst) {
            apply_batch_part(payload, range);
        }
        offset += (size + step_align - 1) / step_align * step_align;
    }
}

static uint32_t replayed_after;

static void apply_message(JuiBytes steps, const JuiReplayMessage *message) {
    uint32_t low = message->first > replayed_after ? message->first : replayed_after + 1;
    Wanted range = {low, message->count > 0 ? message->first + message->count - 1 : 0, false};
    if (message->count > 0) {
        apply_steps(steps, &range);
    }
}

static void bind_noted(const JuiReplayEntry *entry) {
    JuiReplayPackages packages;
    memcpy(&packages, entry->bytes.bytes, sizeof packages);
    packages_bind(&twin, packages.bound);
}

static bool replay_aside(JuiBytes steps, const JuiReplayEntry *entry) {
    if (entry->kind == jui_replay_input) {
        twin_refused += jui_engine_apply(&twin, entry->bytes) != jui_apply_ok ? 1 : 0;
    } else if (entry->kind == jui_replay_message) {
        JuiReplayMessage message;
        memcpy(&message, entry->bytes.bytes, sizeof message);
        apply_message(steps, &message);
    } else if (entry->kind == jui_replay_package && entry->bytes.length >= sizeof(JuiReplayPackages)) {
        bind_noted(entry);
    }
    jui_snapshot_passed(&twin, entry);
    return entry->kind != jui_replay_frame;
}

static bool replay_entry(JuiBytes steps, const JuiReplayEntry *entry, uint32_t *frames) {
    if (replay_aside(steps, entry)) {
        return true;
    }
    JuiReplayFrame frame;
    memcpy(&frame, entry->bytes.bytes, sizeof frame);
    jui_engine_frame(&twin);
    *frames += 1;
    if (twin.frame.digest != frame.digest) {
        return fprintf(stderr, "replay: frame %u has digest %016llx, the recording %016llx\n", *frames,
                       (unsigned long long)twin.frame.digest, (unsigned long long)frame.digest) < 0;
    }
    return true;
}

static bool replay_from(JuiBytes steps, JuiBytes log, uint32_t offset) {
    uint32_t frames = 0;
    JuiReplayEntry entry;
    bool same = true;
    while (same && jui_replay_next(log, &offset, &entry)) {
        same = replay_entry(steps, &entry, &frames);
    }
    return same;
}

static bool fresh_twin(void) {
    jui_engine_init(&twin);
    twin.preferences_record.motion = motion;
    replayed_after = 0;
    return session_theme(&chosen);
}

static bool restore_snapshot(JuiBytes steps, JuiBytes log, uint32_t *offset, const JuiSnapshotState *state) {
    Wanted before = {0, state->sequence, true};
    apply_steps(steps, &before);
    replayed_after = state->sequence;
    JuiReplayEntry entry;
    bool applied = jui_replay_next(log, offset, &entry);
    while (applied && entry.kind == jui_replay_snapshot) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok && jui_replay_next(log, offset, &entry);
    }
    applied = applied && jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    packages_bind(&twin, state->packages);
    return applied;
}

static JuiSnapshotState found_state;

static bool verify_snapshot(JuiBytes steps, JuiBytes log, bool needed) {
    uint32_t offset = 0;
    JuiSnapshotState *state = &found_state;
    JuiSnapshotStatus found = jui_snapshot_find(log, &offset, state);
    if (found == jui_snapshot_layout) {
        return fprintf(stderr, "replay: the snapshot was written with another state layout\n") < 0;
    }
    if (found != jui_snapshot_ok) {
        return !needed || fprintf(stderr, "replay: the ring dropped entries and holds no whole snapshot\n") < 0;
    }
    if (!fresh_twin() || !restore_snapshot(steps, log, &offset, state)) {
        return fprintf(stderr, "replay: the newest snapshot does not restore\n") < 0;
    }
    return replay_from(steps, log, offset) || fprintf(stderr, "replay: from the newest snapshot\n") < 0;
}

bool session_verify(JuiBytes steps, const char *directory) {
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    JuiReplayHeader header;
    if (unrecorded > 0 || replay.lost || !jui_replay_header(log, &header)) {
        return fprintf(stderr, "replay: the recording is incomplete\n") < 0;
    }
    bool whole = header.dropped == 0;
    if (whole && (!fresh_twin() || !replay_from(steps, log, 0))) {
        return false;
    }
    return verify_snapshot(steps, log, !whole) && runner_save(directory, "replay.log", log);
}
