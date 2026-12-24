#include <stdlib.h>
#include <string.h>

#include "core/host/host.h"
#include "core/replay/replay.h"
#include "core/snapshot/snapshot.h"
#include "packages.h"
#include "runner.h"
#include "rt/platform.h"

enum {
    argument_ring = 1,
    argument_steps = 2,
    argument_out = 3,
    argument_theme = 4,
    argument_mode = 5,
    argument_density = 6,
    argument_options = 7,
    argument_count = 8,
    plain_scale = 100,
    ring_capacity = 262144,
    exit_unreadable = 2,
    exit_gap = 3
};

typedef struct {
    uint32_t frames;
    uint32_t gaps;
    uint32_t messages;
    uint32_t message_gaps;
    uint32_t refused;
    bool written;
} Tally;

typedef struct {
    JuiBytes records;
    uint32_t offset;
} Stream;

static _Alignas(8) uint8_t ring_bytes[ring_capacity];
static _Alignas(8) uint8_t steps[steps_capacity];
static _Alignas(8) uint8_t protocol[steps_capacity];
static JuiEngine engine;
static Invariants checks;
static FILE *report;

static uint32_t read_word(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, sizeof word);
    return word;
}

static uint32_t keep_protocol(JuiBytes batch, uint32_t kept) {
    uint32_t offset = 0;
    while (offset + records_header_bytes <= batch.length) {
        RecordsHeader header;
        memcpy(&header, batch.bytes + offset, sizeof header);
        if (header.length < records_header_bytes || header.length > batch.length - offset) {
            return kept;
        }
        bool fits = header.length <= sizeof protocol - kept;
        if ((header.kind < records_kind_pointer || header.kind == records_kind_log_append) && fits) {
            memcpy(protocol + kept, batch.bytes + offset, header.length);
            kept += header.length;
        }
        offset += header.length;
    }
    return kept;
}

static Stream read_steps(JuiBytes all, uint32_t *options) {
    uint32_t offset = 0;
    uint32_t kept = 0;
    while (offset + step_header_bytes <= all.length) {
        uint32_t tag = read_word(all.bytes + offset);
        uint32_t size = read_word(all.bytes + offset + sizeof(uint32_t));
        offset += step_header_bytes;
        if (size > all.length - offset) {
            break;
        }
        JuiBytes payload = {all.bytes + offset, size};
        if (tag == step_records || tag == step_burst) {
            kept = keep_protocol(payload, kept);
        }
        if (tag == step_options && size >= sizeof(uint32_t)) {
            *options |= read_word(payload.bytes) & (option_check_mask | option_full_motion);
        }
        offset += (size + step_align - 1) / step_align * step_align;
    }
    Stream stream = {{protocol, kept}, 0};
    return stream;
}

static bool next_protocol(Stream *stream, JuiBytes *record) {
    if (stream->offset + records_header_bytes > stream->records.length) {
        return false;
    }
    uint32_t length = read_word(stream->records.bytes + stream->offset);
    record->bytes = stream->records.bytes + stream->offset;
    record->length = length;
    stream->offset += length;
    return true;
}

static void apply(JuiBytes record, uint32_t index, Tally *tally) {
    if (engine.action_count > 0) {
        jui_engine_outbox_clear(&engine);
    }
    invariants_note(&checks, record);
    checks.cause = index;
    tally->refused += jui_engine_apply(&engine, record) != jui_apply_ok ? 1 : 0;
}

static void apply_message(Stream *stream, const JuiReplayEntry *entry, uint32_t index, Tally *tally) {
    JuiReplayMessage message;
    memcpy(&message, entry->bytes.bytes, sizeof message);
    tally->messages++;
    uint32_t kind = records_kind_pointer;
    uint32_t applied = 0;
    JuiBytes record = {0, 0};
    while (kind != records_kind_commit && next_protocol(stream, &record)) {
        kind = read_word(record.bytes + sizeof(uint32_t));
        apply(record, index, tally);
        applied++;
    }
    tally->message_gaps += kind != records_kind_commit ? 1 : 0;
    if (applied != message.count) {
        tally->written &= fprintf(report, "count %u %u %u %u\n", tally->messages, index, applied, message.count) > 0;
    }
}

static void check_frame(const JuiReplayEntry *entry, uint32_t index, Tally *tally) {
    JuiReplayFrame frame;
    memcpy(&frame, entry->bytes.bytes, sizeof frame);
    invariants_before_frame(&checks, &engine);
    jui_engine_frame(&engine);
    tally->frames++;
    if (engine.frame.digest != frame.digest) {
        tally->gaps++;
        tally->written &= fprintf(report, "gap %u %u %016llx %016llx\n", tally->frames, index, (unsigned long long)engine.frame.digest,
                                  (unsigned long long)frame.digest) > 0;
    }
    invariants_frame(&checks, &engine);
    if (runner_contrast(&checks, &engine) + runner_still(&checks, &engine) > 0) {
        runner_found(&checks, &engine);
    }
    jui_engine_outbox_clear(&engine);
}

static void bind_noted(const JuiReplayEntry *entry) {
    JuiReplayPackages packages;
    memcpy(&packages, entry->bytes.bytes, sizeof packages);
    packages_bind(&engine, packages.bound);
}

static void replay_entry(Stream *stream, const JuiReplayEntry *entry, uint32_t index, Tally *tally) {
    jui_snapshot_passed(&engine, entry);
    if (entry->kind == jui_replay_input) {
        apply(entry->bytes, index, tally);
    }
    if (entry->kind == jui_replay_message && entry->bytes.length >= sizeof(JuiReplayMessage)) {
        apply_message(stream, entry, index, tally);
    }
    if (entry->kind == jui_replay_frame && entry->bytes.length >= sizeof(JuiReplayFrame)) {
        check_frame(entry, index, tally);
    }
    if (entry->kind == jui_replay_package && entry->bytes.length >= sizeof(JuiReplayPackages)) {
        bind_noted(entry);
    }
}

static int refuse(const char *reason) {
    return fprintf(stderr, "ring_check: %s\n", reason) >= 0 ? exit_unreadable : exit_unreadable;
}

static int replay_ring(JuiBytes log, const JuiReplayHeader *header, Stream *stream) {
    Tally tally = {0, 0, 0, 0, 0, true};
    uint32_t offset = 0;
    JuiReplayEntry entry;
    uint32_t index = 0;
    while (index < header->entries && jui_replay_next(log, &offset, &entry)) {
        replay_entry(stream, &entry, index, &tally);
        index++;
    }
    bool written = fprintf(report, "frames %u gaps %u messages %u message_gaps %u refused %u entries %u of %u\n", tally.frames,
                           tally.gaps, tally.messages, tally.message_gaps, tally.refused, index, header->entries) > 0;
    if (!written || !tally.written) {
        return EXIT_FAILURE;
    }
    if (index < header->entries) {
        return refuse("the ring ends before its header's entry count");
    }
    return tally.gaps > 0 || tally.message_gaps > 0 ? exit_gap : EXIT_SUCCESS;
}

static FILE *open_report(const char *directory) {
    static char path[path_capacity];
    int written = snprintf(path, sizeof path, "%s/ring.txt", directory);
    return written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
}

static void say_fonts(const JuiReplayHeader *header) {
    if (jui_replay_fonts_late(header)) {
        fputs("ring_check: fonts came late or not at all, the replay is not exact\n", stderr);
    }
}

static int check(const char *const *arguments) {
    JuiBytes log = {ring_bytes, runner_load(arguments[argument_ring], ring_bytes, sizeof ring_bytes)};
    JuiReplayHeader header;
    if (!jui_replay_header(log, &header)) {
        return refuse("the file does not start with a replay ring header");
    }
    if (header.build != (records_layout_hash ^ sdk_abi_hash)) {
        return refuse("the ring comes from a build with other records or another SDK");
    }
    if (header.dropped > 0) {
        return refuse("the ring dropped its oldest entries; replaying needs the session from its start");
    }
    say_fonts(&header);
    JuiBytes all = {steps, runner_load(arguments[argument_steps], steps, sizeof steps)};
    uint32_t options = runner_number(arguments[argument_options]);
    Stream stream = read_steps(all, &options);
    uint32_t theme = runner_number(arguments[argument_theme]);
    uint32_t mode = runner_number(arguments[argument_mode]);
    uint32_t density = runner_number(arguments[argument_density]);
    uint32_t motion = (options & option_full_motion) != 0 ? records_motion_full : records_motion_reduced;
    bool themed = runner_fonts() && jui_host_preferences(mode, 0, motion, plain_scale) && jui_host_theme(theme, mode, density);
    jui_engine_init(&engine);
    engine.preferences_record.motion = motion;
    invariants_start(&checks, options & option_check_mask);
    if (!themed || !runner_found_open(arguments[argument_out])) {
        return refuse("cannot set the theme or open the output directory");
    }
    report = open_report(arguments[argument_out]);
    int status = report != 0 ? replay_ring(log, &header, &stream) : EXIT_FAILURE;
    bool closed = report != 0 && fclose(report) == 0;
    return runner_found_close() && closed ? status : EXIT_FAILURE;
}

int main(int count, char **arguments) {
    if (count != argument_count) {
        return fputs("usage: ring_check RING STEPS OUT THEME MODE DENSITY OPTIONS\n", stderr) >= 0 ? exit_unreadable : exit_unreadable;
    }
    return check((const char *const *)arguments);
}
