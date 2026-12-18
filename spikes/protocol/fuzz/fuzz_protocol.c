#include <stdlib.h>
#include <string.h>

#include "jui_inspect.h"
#include "jui_protocol.h"

struct run_log {
    uint64_t digest;
    struct jui_protocol *protocol;
};

static const char *const text_required[] = {"text", NULL};
static const char *const child_required[] = {"child", NULL};
static const char *const children_required[] = {"children", NULL};
static const char *const button_required[] = {"child", "action", NULL};
static const char *const nothing_required[] = {NULL};
static const char *const basic_names[] = {"Text", "Column", "Row", "List", "Card", "Button", "Divider", "Image"};
static const char *const *const basic_required[] = {text_required,  children_required, children_required,
                                                      children_required, child_required, button_required,
                                                      nothing_required, nothing_required};
static const char *const extra_names[] = {"Badge"};
static const char *const label_required[] = {"label", NULL};
static const char *const *const extra_required[] = {label_required};
static const struct jui_catalog basic_catalog = {"https://a2ui.org/catalogs/basic/v1/catalog.json", "1.0", basic_names,
                                                 basic_required, 8};
static const struct jui_catalog short_catalog = {"basic", "1.0", basic_names, basic_required, 8};
static const struct jui_catalog extra_catalog = {"extra", "1.0", extra_names, extra_required, 1};
static const struct jui_catalog *const fuzz_catalogs[] = {&basic_catalog, &short_catalog, &extra_catalog};

static struct jui_protocol whole_run;
static struct jui_protocol chunked_run;

static uint64_t mix(uint64_t digest, const void *bytes, size_t length)
{
    const unsigned char *cursor = bytes;
    size_t index;
    for (index = 0; index < length; index++) {
        digest = (digest ^ cursor[index]) * 1099511628211ull;
    }
    return digest;
}

static void record(void *context, const struct jui_result *result)
{
    struct run_log *log = context;
    uint32_t code = (uint32_t)result->code;
    if ((unsigned)result->code >= JUI_CODE_COUNT || jui_check_store(&log->protocol->store) != 0) {
        abort();
    }
    log->digest = mix(log->digest, &code, sizeof code);
    log->digest = mix(log->digest, result->path, strlen(result->path));
    log->digest = mix(log->digest, result->surface_id, strlen(result->surface_id));
}

static void start(struct jui_protocol *protocol, struct run_log *log, uint8_t flags)
{
    struct jui_config config;
    memset(&config, 0, sizeof config);
    log->digest = 1469598103934665603ull;
    log->protocol = protocol;
    config.strict = flags & 1;
    if (flags & 2) {
        config.catalogs = fuzz_catalogs;
        config.catalog_count = (uint8_t)(sizeof fuzz_catalogs / sizeof fuzz_catalogs[0]);
    }
    config.on_result = record;
    config.context = log;
    jui_protocol_init(protocol, &config);
}

static void feed_in_chunks(const uint8_t *data, size_t size, uint64_t seed)
{
    size_t offset = 0;
    while (offset < size) {
        size_t step;
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        step = 1 + (size_t)((seed >> 33) % 64);
        if (step > size - offset) {
            step = size - offset;
        }
        jui_protocol_feed(&chunked_run, (const char *)data + offset, step);
        offset += step;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct run_log whole_log;
    struct run_log chunked_log;
    uint8_t flags;
    if (size == 0) {
        return 0;
    }
    flags = data[0];
    data++;
    size--;
    start(&whole_run, &whole_log, flags);
    jui_protocol_feed(&whole_run, (const char *)data, size);
    jui_protocol_end_frame(&whole_run);
    start(&chunked_run, &chunked_log, flags);
    feed_in_chunks(data, size, mix(1469598103934665603ull, data, size < 16 ? size : 16) ^ size);
    jui_protocol_end_frame(&chunked_run);
    if (whole_log.digest != chunked_log.digest ||
        memcmp(&whole_run.store, &chunked_run.store, sizeof whole_run.store) != 0 ||
        jui_check_store(&whole_run.store) != 0) {
        abort();
    }
    return 0;
}
