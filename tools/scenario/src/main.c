#include <stdlib.h>
#include <string.h>

#include "core/host/host.h"
#include "tools/scenario/src/rest.h"
#include "runner.h"
#include "rt/platform.h"

enum {
    argument_steps = 1,
    argument_out = 2,
    argument_theme = 3,
    argument_mode = 4,
    argument_density = 5,
    argument_count = 6,
    lcg_multiplier = 1664525,
    lcg_increment = 1013904223,
    lcg_bit = 16
};

static _Alignas(8) uint8_t steps[steps_capacity];
static Applied applied;
static uint32_t run_options;
static bool stepping;

static uint32_t read_word(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, sizeof word);
    return word;
}

bool runner_input_frames(void) {
    return (run_options & option_checks_only) == 0;
}

bool runner_beside(void) {
    return (run_options & option_beside) != 0;
}

bool runner_finger(void) {
    return (run_options & option_finger) != 0;
}

static uint32_t extra_state;

static bool extra_frame(void) {
    uint32_t seed = run_options >> option_seed_shift;
    if (seed == 0) {
        return true;
    }
    extra_state = extra_state == 0 ? seed : extra_state * lcg_multiplier + lcg_increment;
    return (extra_state >> lcg_bit) % 2 != 0;
}

static bool news;

static bool protocol_kind(uint32_t kind) {
    return kind < records_kind_pointer || kind == records_kind_log_append;
}

static void show_news(JuiBytes record, uint32_t kind) {
    RecordsPointer pointer;
    news = news || protocol_kind(kind);
    if (stepping || !news || kind != records_kind_pointer || record.length < sizeof pointer) {
        return;
    }
    memcpy(&pointer, record.bytes, sizeof pointer);
    if (pointer.phase == records_pointer_down) {
        session_settle();
        news = false;
    }
}

static void around_record(uint32_t kind, bool before) {
    bool input = kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text;
    bool every = (run_options & (option_full_motion | option_checks_only)) == option_full_motion && !protocol_kind(kind);
    if (before && (input || every) && (run_options & option_checks_only) == 0) {
        session_settle();
    }
    if (!before && !protocol_kind(kind) && (run_options & option_extra_frames) != 0 && extra_frame()) {
        session_frame();
    }
    if (!before && every) {
        session_frame();
    }
    bool traced = kind == records_kind_pointer || kind == records_kind_frame;
    if (!before && traced && (run_options & option_trace_scroll) != 0) {
        runner_trace_scroll(session_engine(), kind);
    }
}

static void apply_record(JuiBytes record, uint32_t kind) {
    bool input = kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text;
    if (input) {
        runner_timing_input();
    }
    uint64_t started = runner_timing_now();
    JuiApplyStatus status = runner_person(record);
    if (kind < records_kind_pointer) {
        runner_timing_part(started);
    }
    applied.applied++;
    applied.first_status = applied.refused == 0 ? status : applied.first_status;
    applied.first_refused = applied.refused == 0 ? applied.applied : applied.first_refused;
    applied.refused += status != jui_apply_ok ? 1 : 0;
}

static void apply_batch(JuiBytes batch, bool burst) {
    uint32_t offset = 0;
    if (burst) {
        around_record(records_kind_key, true);
    }
    while (offset + records_header_bytes <= batch.length) {
        uint32_t length = read_word(batch.bytes + offset);
        if (length < records_header_bytes || length > batch.length - offset) {
            break;
        }
        JuiBytes record = {batch.bytes + offset, length};
        uint32_t kind = read_word(batch.bytes + offset + sizeof(uint32_t));
        if (!burst) {
            around_record(kind, true);
            show_news(record, kind);
        }
        apply_record(record, kind);
        around_record(kind, false);
        offset += length;
    }
    runner_timing_message();
}

static bool run_check(const Check *check) {
    static char path[path_capacity];
    session_frame();
    news = false;
    JuiEngine *engine = session_engine();
    int written = snprintf(path, sizeof path, "%s/check-%u.txt", check->directory, check->index);
    FILE *file = stepping ? stdout : written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
    bool done = file != 0 && runner_dump(file, engine, &applied, check->paths);
    done = done && ((run_options & option_painted) == 0 || runner_painted(file, engine));
    if (stepping) {
        done = fprintf(stdout, "checked %u\n", check->index) > 0 && fflush(stdout) == 0 && done;
    } else {
        done = file != 0 && fclose(file) == 0 && done;
    }
    jui_engine_outbox_clear(engine);
    memset(&applied, 0, sizeof applied);
    if (!done || (check->flags & check_raster) == 0) {
        return done;
    }
    written = snprintf(path, sizeof path, "%s/check-%u.ppm", check->directory, check->index);
    return written > 0 && (size_t)written < sizeof path && runner_raster(engine, path);
}

static bool run_a11y(JuiBytes payload) {
    AccessStep access;
    if (payload.length < sizeof access) {
        return false;
    }
    memcpy(&access, payload.bytes, sizeof access);
    return runner_a11y(&access);
}

static bool run_step(const char *directory, uint32_t tag, JuiBytes payload) {
    if (tag == step_records || tag == step_burst) {
        apply_batch(payload, tag == step_burst);
        return true;
    }
    if (payload.length < step_header_bytes) {
        return false;
    }
    if (tag == step_options) {
        run_options = read_word(payload.bytes);
        session_options(run_options);
        return true;
    }
    if (tag == step_packages) {
        session_packages(read_word(payload.bytes), read_word(payload.bytes + sizeof(uint32_t)) != 0);
        return true;
    }
    if (tag == step_a11y) {
        return run_a11y(payload);
    }
    if (tag == step_tap) {
        uint64_t time = 0;
        memcpy(&time, payload.bytes + sizeof time, sizeof time);
        return runner_tap(read_word(payload.bytes), read_word(payload.bytes + sizeof(uint32_t)), time);
    }
    if (tag != step_check) {
        return false;
    }
    Check check = {directory, read_word(payload.bytes), read_word(payload.bytes + sizeof(uint32_t)), {0, 0}};
    check.paths.bytes = payload.bytes + step_header_bytes;
    check.paths.length = payload.length - step_header_bytes;
    return run_check(&check);
}

static bool run_steps(const char *directory, uint32_t length) {
    uint32_t offset = 0;
    bool done = true;
    while (done && offset + step_header_bytes <= length) {
        uint32_t tag = read_word(steps + offset);
        uint32_t size = read_word(steps + offset + sizeof(uint32_t));
        offset += step_header_bytes;
        done = size <= length - offset;
        JuiBytes payload = {steps + offset, done ? size : 0};
        done = done && run_step(directory, tag, payload);
        offset += (size + step_align - 1) / step_align * step_align;
    }
    return done;
}

static bool read_exactly(uint8_t *into, uint32_t length) {
    return length == 0 || fread(into, 1, length, stdin) == length;
}

static uint32_t no_steps(void) {
    (void)fprintf(stderr, "the steps of this run do not load, or do not fit in %zu bytes (steps_capacity)\n", sizeof steps);
    return 0;
}

static uint32_t step_stdin(const char *directory) {
    uint32_t length = 0;
    bool done = true;
    while (done && length + step_header_bytes <= sizeof steps && read_exactly(steps + length, step_header_bytes)) {
        uint32_t tag = read_word(steps + length);
        uint32_t size = read_word(steps + length + sizeof(uint32_t));
        uint32_t padded = (size + step_align - 1) / step_align * step_align;
        uint32_t start = length + step_header_bytes;
        if (padded > sizeof steps - start) {
            return no_steps();
        }
        done = read_exactly(steps + start, padded);
        JuiBytes payload = {steps + start, done ? size : 0};
        done = done && run_step(directory, tag, payload);
        length = done ? start + padded : 0;
    }
    return done && feof(stdin) ? length : 0;
}

static uint32_t load_steps(const char *path, const char *directory) {
    stepping = strcmp(path, "-") == 0;
    if (!stepping) {
        uint32_t length = runner_load(path, steps, sizeof steps);
        return length > 0 ? length : no_steps();
    }
    runner_found_echo(stdout);
    return step_stdin(directory);
}

static bool write_rest(const char *directory) {
    static char path[path_capacity];
    int written = snprintf(path, sizeof path, "%s/rest.txt", directory);
    FILE *file = written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
    if (file == 0) {
        return false;
    }
    Rest rest = rest_measure(session_engine());
    for (uint32_t index = 0; index < rest_windows; index++) {
        const RestWindow *window = &rest.windows[index];
        fprintf(file, "window %u %u %u\n", window->turns, window->drawn, window->most);
    }
    fprintf(file, "still %llu %s\n", (unsigned long long)rest.still_after, rest.cause);
    if (rest.next != UINT64_MAX) {
        fprintf(file, "next %llu\n", (unsigned long long)rest.next);
    }
    return fclose(file) == 0;
}

int main(int count, char **arguments) {
    bool records = count == argument_out && strcmp(arguments[argument_steps], "records") == 0;
    if (records || (count == argument_out && strcmp(arguments[argument_steps], "messages") == 0)) {
        return runner_messages(stdin, stdout, records) ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (count != argument_count) {
        return fputs("usage: runner STEPS|- OUT THEME MODE DENSITY, or runner messages|records\n", stderr) >= 0 ? EXIT_FAILURE : EXIT_FAILURE;
    }
    Theme theme = {runner_number(arguments[argument_theme]), runner_number(arguments[argument_mode]), runner_number(arguments[argument_density])};
    bool themed = runner_fonts() && session_theme(&theme);
    session_start(&theme);
    bool opened = themed && runner_found_open(arguments[argument_out]);
    runner_trace_open(arguments[argument_out]);
    uint32_t length = opened ? load_steps(arguments[argument_steps], arguments[argument_out]) : 0;
    bool done = length > 0 && (stepping || run_steps(arguments[argument_out], length));
    session_last();
    JuiBytes recorded = {steps, length};
    done = runner_found_close() && runner_trace_close() && done && session_verify(recorded, arguments[argument_out]);
    done = runner_timing_write(arguments[argument_out]) && done;
    done = write_rest(arguments[argument_out]) && done;
    return done ? EXIT_SUCCESS : EXIT_FAILURE;
}
