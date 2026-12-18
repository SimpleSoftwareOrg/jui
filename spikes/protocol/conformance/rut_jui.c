#include <stdio.h>
#include <string.h>

#include "jui_data.h"
#include "jui_inspect.h"
#include "jui_protocol.h"
#include "rut.h"

struct jui_subject {
    struct jui_protocol protocol;
    struct jui_catalog catalogs[JUI_CATALOG_CAP];
    const struct jui_catalog *catalog_list[JUI_CATALOG_CAP];
    struct jui_result first_failure;
    int failed;
};

static struct jui_subject subject;

static void copy_text(char *out, const char *text)
{
    snprintf(out, RUT_TEXT_CAP, "%s", text != NULL ? text : "");
}

static void on_result(void *context, const struct jui_result *result)
{
    (void)context;
    if (result->code != JUI_OK && !subject.failed) {
        subject.failed = 1;
        subject.first_failure = *result;
    }
}

static enum rut_status jui_open(const struct rut_session *session)
{
    struct jui_config config;
    size_t index;
    if (session->catalog_count > JUI_CATALOG_CAP) {
        return RUT_NOT_IMPLEMENTED;
    }
    for (index = 0; index < session->catalog_count; index++) {
        const struct rut_catalog *source = session->catalogs[index];
        struct jui_catalog *copy = &subject.catalogs[index];
        copy->catalog_id = source->catalog_id;
        copy->protocol_version = source->protocol_version;
        copy->component_names = source->component_names;
        copy->required_properties = source->required_properties;
        copy->component_count = source->component_count;
        subject.catalog_list[index] = copy;
    }
    memset(&config, 0, sizeof config);
    config.strict = (uint8_t)(session->strict != 0);
    config.catalog_count = (uint8_t)session->catalog_count;
    config.catalogs = subject.catalog_list;
    config.on_result = on_result;
    jui_protocol_init(&subject.protocol, &config);
    return RUT_OK;
}

static enum rut_status jui_process(const char *message, size_t length, struct rut_error *error)
{
    subject.failed = 0;
    jui_protocol_feed(&subject.protocol, message, length);
    jui_protocol_feed(&subject.protocol, "\n", 1);
    jui_protocol_end_frame(&subject.protocol);
    if (!subject.failed) {
        return RUT_OK;
    }
    copy_text(error->code, jui_code_name(subject.first_failure.code));
    copy_text(error->surface_id, subject.first_failure.surface_id);
    copy_text(error->path, subject.first_failure.path);
    copy_text(error->message, subject.first_failure.message);
    return RUT_ERROR;
}

static uint8_t find_surface(const char *surface_id)
{
    uint8_t surface = jui_surface_lookup(&subject.protocol, surface_id, (uint32_t)strlen(surface_id));
    if (surface == 0 || !(subject.protocol.store.surfaces.flags[surface] & JUI_SURFACE_ACTIVE)) {
        return 0;
    }
    return surface;
}

static enum rut_status jui_surface_exists(const char *surface_id)
{
    return find_surface(surface_id) != 0 ? RUT_OK : RUT_ABSENT;
}

static enum rut_status jui_send_data_model(const char *surface_id, int *enabled)
{
    uint8_t surface = find_surface(surface_id);
    if (surface == 0) {
        return RUT_ABSENT;
    }
    *enabled = (subject.protocol.store.surfaces.flags[surface] & JUI_SURFACE_SEND_DATA_MODEL) != 0;
    return RUT_OK;
}

static enum rut_status finish_write(uint32_t written, char *out, size_t capacity)
{
    if (written == JUI_WRITE_OVERFLOW || written >= capacity) {
        return RUT_OVERFLOW;
    }
    out[written] = '\0';
    return RUT_OK;
}

static enum rut_status jui_components(const char *surface_id, char *out, size_t capacity)
{
    uint8_t surface = find_surface(surface_id);
    if (surface == 0) {
        return RUT_ABSENT;
    }
    return finish_write(jui_write_surface_components(&subject.protocol.store, surface, out, (uint32_t)capacity), out,
                        capacity);
}

static int is_root_pointer(const char *pointer)
{
    while (*pointer == '/') {
        pointer++;
    }
    return *pointer == '\0';
}

static enum rut_status jui_data(const char *surface_id, const char *pointer, char *out, size_t capacity,
                                struct rut_error *error)
{
    struct jui_store *store = &subject.protocol.store;
    uint8_t surface = find_surface(surface_id);
    uint16_t root;
    uint16_t node = 0;
    enum jui_code code;
    if (surface == 0) {
        return RUT_ABSENT;
    }
    root = store->surfaces.data_root[surface];
    if (root == 0 && is_root_pointer(pointer)) {
        return finish_write((uint32_t)snprintf(out, capacity, "{}"), out, capacity);
    }
    code = data_get(store, root, pointer, (uint32_t)strlen(pointer), &node);
    if (code != JUI_OK) {
        copy_text(error->code, jui_code_name(code));
        copy_text(error->surface_id, surface_id);
        copy_text(error->path, pointer);
        copy_text(error->message, store->detail);
        return RUT_ERROR;
    }
    if (node == 0) {
        return RUT_ABSENT;
    }
    return finish_write(jui_write_data(store, node, out, (uint32_t)capacity), out, capacity);
}

const struct renderer_under_test renderer_under_test = {
    "jui-protocol-spike", jui_open, jui_process, jui_surface_exists, jui_send_data_model, jui_components, jui_data,
};
