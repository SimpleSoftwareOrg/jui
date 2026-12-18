#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#include "jui_inspect.h"
#include "jui_protocol.h"

#define FILE_CAP (1u << 20)
#define TARGET_BYTES (256.0 * 1024.0 * 1024.0)
#define COMPONENT_ROW_BYTES 18u
#define COMPONENT_INDEX_BYTES_PER_ROW (JUI_COMPONENT_SLOT_CAP * 2u / JUI_COMPONENT_CAP)
#define PROPERTY_ROW_BYTES 8u
#define EDGE_ROW_BYTES 5u
#define ATOM_ROW_BYTES (10u + JUI_ATOM_SLOT_CAP * 2u / JUI_ATOM_CAP)
#define DATA_NODE_ROW_BYTES 19u

struct counters {
    uint32_t results;
    uint32_t failures;
};

struct message_pair {
    char bytes[FILE_CAP];
    size_t create_length;
    size_t message_length;
    const char *message;
};

static struct jui_protocol subject;
static struct message_pair pair;

static void count_result(void *context, const struct jui_result *result)
{
    struct counters *counters = context;
    counters->results++;
    counters->failures += result->code != JUI_OK;
}

static double now_seconds(void)
{
    struct timespec moment;
    clock_gettime(CLOCK_MONOTONIC, &moment);
    return (double)moment.tv_sec + (double)moment.tv_nsec * 1e-9;
}

static int load_pair(const char *path)
{
    FILE *file = fopen(path, "rb");
    size_t length;
    char *newline;
    if (file == NULL) {
        return 0;
    }
    length = fread(pair.bytes, 1, FILE_CAP - 1, file);
    fclose(file);
    pair.bytes[length] = 0;
    newline = strchr(pair.bytes, '\n');
    if (newline == NULL) {
        return 0;
    }
    pair.create_length = (size_t)(newline - pair.bytes) + 1;
    pair.message = pair.bytes + pair.create_length;
    pair.message_length = length - pair.create_length;
    return 1;
}

static void start(struct counters *counters)
{
    struct jui_config config;
    memset(&config, 0, sizeof config);
    memset(counters, 0, sizeof *counters);
    config.on_result = count_result;
    config.context = counters;
    jui_protocol_init(&subject, &config);
    jui_protocol_feed(&subject, pair.bytes, pair.create_length);
}

static const char reset_lines[] = "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"bench\"}}\n";

static void feed_chunked(size_t chunk, int fresh)
{
    size_t offset = 0;
    if (fresh) {
        jui_protocol_feed(&subject, reset_lines, sizeof reset_lines - 1);
        jui_protocol_feed(&subject, pair.bytes, pair.create_length);
    }
    while (offset < pair.message_length) {
        size_t step = pair.message_length - offset < chunk ? pair.message_length - offset : chunk;
        jui_protocol_feed(&subject, pair.message + offset, step);
        offset += step;
    }
}

static double measure(size_t chunk, int fresh, struct counters *counters)
{
    unsigned iterations = (unsigned)(TARGET_BYTES / (double)pair.message_length / (chunk == 1 ? 8.0 : 1.0)) + 1;
    unsigned index;
    double begin;
    double seconds;
    start(counters);
    feed_chunked(chunk, fresh);
    begin = now_seconds();
    for (index = 0; index < iterations; index++) {
        feed_chunked(chunk, fresh);
    }
    seconds = now_seconds() - begin;
    return (double)pair.message_length * iterations / seconds / 1e6;
}

static void longest_string_and_depth(uint32_t *longest, uint32_t *depth)
{
    uint32_t current = 0;
    uint32_t level = 0;
    int in_string = 0;
    size_t index;
    *longest = 0;
    *depth = 0;
    for (index = 0; index < pair.message_length; index++) {
        char byte = pair.message[index];
        if (in_string) {
            if (byte == '\\') {
                index++;
                current++;
            } else if (byte == '"') {
                in_string = 0;
                *longest = current > *longest ? current : *longest;
            } else {
                current++;
            }
        } else if (byte == '"') {
            in_string = 1;
            current = 0;
        } else if (byte == '{' || byte == '[') {
            level++;
            *depth = level > *depth ? level : *depth;
        } else if (byte == '}' || byte == ']') {
            level--;
        }
    }
}

static void report_tables(const char *label)
{
    const struct jui_store *store = &subject.store;
    uint32_t components = store->components.live;
    uint32_t properties = (uint32_t)store->properties.used - 1;
    uint32_t edges = (uint32_t)store->edges.used - 1;
    uint32_t longest;
    uint32_t depth;
    longest_string_and_depth(&longest, &depth);
    const struct jui_arena *values = &store->arenas[JUI_ARENA_VALUES];
    const struct jui_arena *atoms = &store->arenas[JUI_ARENA_ATOMS];
    printf("  %s after one message: components %u, properties %u, edges %u, atoms %u, data nodes %u (peak %u), value arena %u B (high water %u B, compactions %u), atom arena %u B, max depth %u, longest string %u B\n",
           label, components, properties, edges, store->atoms.live, store->nodes.live, store->nodes.peak_live,
           values->used, values->high_water, values->compactions, atoms->used, depth, longest);
    printf("  %s table bytes in use at peak: %u B of %zu B static\n", label,
           components * (COMPONENT_ROW_BYTES + COMPONENT_INDEX_BYTES_PER_ROW) + properties * PROPERTY_ROW_BYTES +
               edges * EDGE_ROW_BYTES + store->atoms.live * ATOM_ROW_BYTES +
               store->nodes.peak_live * DATA_NODE_ROW_BYTES + values->high_water + atoms->used,
           sizeof subject.store);
    if (components > 0) {
        uint32_t fixed = COMPONENT_ROW_BYTES + COMPONENT_INDEX_BYTES_PER_ROW;
        uint32_t variable = properties * PROPERTY_ROW_BYTES + edges * EDGE_ROW_BYTES + values->used + atoms->used +
                            store->atoms.live * ATOM_ROW_BYTES;
        printf("  %s bytes per component: fixed row %u B, with its properties, edges and arena text %.1f B\n", label,
               fixed, (double)(fixed * components + variable) / components);
    }
}

static void bench_file(const char *directory, const char *name)
{
    char path[1024];
    struct counters counters;
    double whole;
    double four_k;
    double single;
    double replace;
    struct counters replace_counters;
    snprintf(path, sizeof path, "%s/%s.jsonl", directory, name);
    if (!load_pair(path)) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(2);
    }
    start(&counters);
    feed_chunked(pair.message_length, 0);
    report_tables(name);
    replace = measure(pair.message_length, 0, &replace_counters);
    whole = measure(pair.message_length, 1, &counters);
    four_k = measure(4096, 1, &counters);
    single = measure(1, 1, &counters);
    if (replace_counters.failures > 1) {
        printf("| %s | %zu | %.0f | %.0f | %.0f | refused: needs twice the node or arena cap |\n", name,
               pair.message_length, whole, four_k, single);
    } else {
        printf("| %s | %zu | %.0f | %.0f | %.0f | %.0f |\n", name, pair.message_length, whole, four_k, single, replace);
    }
    if (jui_check_store(&subject.store) != 0) {
        printf("store check failed\n");
        exit(1);
    }
}

int main(int argc, char **argv)
{
    static const char *const names[] = {"components_1k", "components_16k", "components_64k",
                                        "data_1k",       "data_16k",       "data_64k"};
    struct rusage usage;
    size_t index;
    if (argc < 2) {
        fprintf(stderr, "usage: bench MESSAGE_DIR\n");
        return 2;
    }
    printf("library-owned static memory: protocol %zu B = tokenizer %zu B + builder %zu B + store %zu B\n",
           sizeof subject, sizeof subject.tokenizer, sizeof subject.builder, sizeof subject.store);
    printf("store tables: value arena %zu, atom arena %zu, atoms %zu, components %zu, properties %zu, edges %zu, data nodes %zu, surfaces %zu, path scratch %zu\n",
           sizeof subject.store.value_bytes, sizeof subject.store.atom_bytes, sizeof subject.store.atoms, sizeof subject.store.components,
           sizeof subject.store.properties, sizeof subject.store.edges, sizeof subject.store.nodes,
           sizeof subject.store.surfaces, sizeof subject.store.path);
    printf("| message | bytes | MB/s whole | MB/s 4 KiB chunks | MB/s 1-byte chunks | MB/s replace in place |\n|---|---|---|---|---|---|\n");
    for (index = 0; index < sizeof names / sizeof names[0]; index++) {
        bench_file(argv[1], names[index]);
    }
    getrusage(RUSAGE_SELF, &usage);
    printf("process max RSS %ld KiB (includes libc and the 1 MiB file buffer)\n", usage.ru_maxrss);
    return 0;
}
