#include <string.h>

#include "core/replay/replay.h"
#include "core/host/host.h"
#include "runner.h"

enum {
    plain_scale = 100
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint32_t twin_refused;
static uint32_t unrecorded;

JuiEngine *session_engine(void) {
    return &engine;
}

static Theme chosen;

bool session_theme(const Theme *theme) {
    bool plain = jui_host_preferences(theme->mode, 0, 0, plain_scale);
    return plain && jui_host_theme(theme->theme, theme->mode, theme->density);
}

void session_start(const Theme *theme) {
    chosen = *theme;
    jui_engine_init(&engine);
    jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash);
    unrecorded = 0;
}

JuiApplyStatus session_apply(JuiBytes record) {
    unrecorded += jui_replay_note_record(&replay, record) ? 0 : 1;
    return jui_engine_apply(&engine, record);
}

void session_frame(void) {
    jui_engine_frame(&engine);
    unrecorded += jui_replay_note_digest(&replay, engine.frame.digest, jui_engine_outbox(&engine).length > 0) ? 0 : 1;
}

static uint32_t read_word(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, sizeof word);
    return word;
}

static bool in_message(const JuiReplayMessage *message, uint32_t sequence) {
    return sequence >= message->first && sequence - message->first < message->count;
}

static void apply_batch_part(JuiBytes batch, const JuiReplayMessage *message) {
    uint32_t offset = 0;
    while (offset + records_header_bytes <= batch.length) {
        RecordsHeader header;
        memcpy(&header, batch.bytes + offset, sizeof header);
        if (header.length < records_header_bytes || header.length > batch.length - offset) {
            return;
        }
        JuiBytes record = {batch.bytes + offset, header.length};
        if (in_message(message, header.sequence) && jui_engine_apply(&twin, record) != jui_apply_ok) {
            twin_refused++;
        }
        offset += header.length;
    }
}

static void apply_message(JuiBytes steps, const JuiReplayMessage *message) {
    uint32_t offset = 0;
    while (offset + step_header_bytes <= steps.length) {
        uint32_t tag = read_word(steps.bytes + offset);
        uint32_t size = read_word(steps.bytes + offset + sizeof(uint32_t));
        offset += step_header_bytes;
        if (size > steps.length - offset) {
            return;
        }
        JuiBytes payload = {steps.bytes + offset, size};
        if (tag == step_records) {
            apply_batch_part(payload, message);
        }
        offset += (size + step_align - 1) / step_align * step_align;
    }
}

static bool replay_entry(JuiBytes steps, const JuiReplayEntry *entry, uint32_t *frames) {
    if (entry->kind == jui_replay_input) {
        twin_refused += jui_engine_apply(&twin, entry->bytes) != jui_apply_ok ? 1 : 0;
        return true;
    }
    if (entry->kind == jui_replay_message) {
        JuiReplayMessage message;
        memcpy(&message, entry->bytes.bytes, sizeof message);
        apply_message(steps, &message);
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

bool session_verify(JuiBytes steps, const char *directory) {
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    JuiReplayHeader header;
    if (unrecorded > 0 || !jui_replay_header(log, &header) || header.dropped > 0) {
        return fprintf(stderr, "replay: the recording is incomplete (%u entries dropped)\n", replay.header.dropped) < 0;
    }
    jui_engine_init(&twin);
    if (!session_theme(&chosen)) {
        return false;
    }
    uint32_t offset = 0;
    uint32_t frames = 0;
    JuiReplayEntry entry;
    bool same = true;
    while (same && jui_replay_next(log, &offset, &entry)) {
        same = replay_entry(steps, &entry, &frames);
    }
    return same && runner_save(directory, "replay.log", log);
}
