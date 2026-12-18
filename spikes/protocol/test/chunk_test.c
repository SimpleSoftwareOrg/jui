#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jui_inspect.h"
#include "jui_protocol.h"

#define INPUT_CAP (1u << 20)

struct run_log {
    uint64_t digest;
    uint32_t results;
    uint32_t failures;
};

static struct jui_protocol subject;
static struct jui_store reference_store;
static char input[INPUT_CAP];

static uint64_t mix_bytes(uint64_t digest, const void *bytes, size_t length)
{
    const unsigned char *cursor = bytes;
    size_t index;
    for (index = 0; index < length; index++) {
        digest = (digest ^ cursor[index]) * 1099511628211ull;
    }
    return digest;
}

static void record_result(void *context, const struct jui_result *result)
{
    struct run_log *log = context;
    uint32_t code = (uint32_t)result->code;
    log->digest = mix_bytes(log->digest, &code, sizeof code);
    log->digest = mix_bytes(log->digest, &result->kind, 1);
    log->digest = mix_bytes(log->digest, result->path, strlen(result->path));
    log->digest = mix_bytes(log->digest, result->surface_id, strlen(result->surface_id));
    if (result->message != NULL) {
        log->digest = mix_bytes(log->digest, result->message, strlen(result->message));
    }
    log->results++;
    log->failures += result->code != JUI_OK;
}

static void start_run(struct run_log *log)
{
    struct jui_config config;
    memset(&config, 0, sizeof config);
    memset(log, 0, sizeof *log);
    log->digest = 1469598103934665603ull;
    config.on_result = record_result;
    config.context = log;
    jui_protocol_init(&subject, &config);
}

static int finish_run(void)
{
    jui_protocol_end_frame(&subject);
    return (int)jui_check_store(&subject.store);
}

static size_t read_input(const char *path)
{
    FILE *file = fopen(path, "rb");
    size_t length;
    if (file == NULL) {
        fprintf(stderr, "cannot open %s\n", path);
        exit(2);
    }
    length = fread(input, 1, INPUT_CAP, file);
    fclose(file);
    return length;
}

static int same_as_reference(const struct run_log *log, const struct run_log *reference)
{
    return log->digest == reference->digest && log->results == reference->results &&
           memcmp(&subject.store, &reference_store, sizeof reference_store) == 0;
}

static int run_split(size_t length, size_t split, const struct run_log *reference)
{
    struct run_log log;
    start_run(&log);
    jui_protocol_feed(&subject, input, split);
    jui_protocol_feed(&subject, input + split, length - split);
    if (finish_run() != 0) {
        return 0;
    }
    return same_as_reference(&log, reference);
}

static int run_chunked(size_t length, size_t chunk, uint64_t seed, const struct run_log *reference)
{
    struct run_log log;
    size_t offset = 0;
    start_run(&log);
    while (offset < length) {
        size_t step = chunk;
        if (seed != 0) {
            seed = seed * 6364136223846793005ull + 1442695040888963407ull;
            step = 1 + (size_t)((seed >> 33) % 97);
        }
        if (step > length - offset) {
            step = length - offset;
        }
        jui_protocol_feed(&subject, input + offset, step);
        offset += step;
    }
    if (finish_run() != 0) {
        return 0;
    }
    return same_as_reference(&log, reference);
}

static int test_file(const char *path, size_t stride)
{
    size_t length = read_input(path);
    struct run_log reference;
    size_t split;
    unsigned splits = 0;
    unsigned mismatches = 0;
    int check;
    uint64_t seed;
    start_run(&reference);
    jui_protocol_feed(&subject, input, length);
    check = finish_run();
    memcpy(&reference_store, &subject.store, sizeof reference_store);
    for (split = 1; split < length; split += stride) {
        splits++;
        mismatches += !run_split(length, split, &reference);
    }
    mismatches += !run_chunked(length, 1, 0, &reference);
    for (seed = 1; seed <= 64; seed++) {
        mismatches += !run_chunked(length, 0, seed, &reference);
    }
    printf("%s: %zu bytes, %u messages, %u refused, store check %d, %u split points + 1-byte + 64 random chunkings, %u mismatches\n",
           path, length, reference.results, reference.failures, check, splits, mismatches);
    return mismatches == 0 && check == 0;
}

int main(int argc, char **argv)
{
    int index;
    int ok = 1;
    size_t stride = 1;
    for (index = 1; index < argc; index++) {
        if (strncmp(argv[index], "--stride=", 9) == 0) {
            stride = (size_t)strtoul(argv[index] + 9, NULL, 10);
            continue;
        }
        ok &= test_file(argv[index], stride == 0 ? 1 : stride);
    }
    printf("chunk property: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
