#ifndef RUT_H
#define RUT_H

#include <stddef.h>
#include <stdint.h>

#define RUT_TEXT_CAP 260

enum rut_status {
    RUT_OK,
    RUT_ERROR,
    RUT_ABSENT,
    RUT_NOT_IMPLEMENTED,
    RUT_OVERFLOW
};

struct rut_catalog {
    const char *catalog_id;
    const char *protocol_version;
    const char *const *component_names;
    const char *const *const *required_properties;
    uint16_t component_count;
};

struct rut_session {
    int strict;
    const struct rut_catalog *const *catalogs;
    size_t catalog_count;
};

struct rut_error {
    char code[RUT_TEXT_CAP];
    char surface_id[RUT_TEXT_CAP];
    char path[RUT_TEXT_CAP];
    char message[RUT_TEXT_CAP];
};

struct renderer_under_test {
    const char *name;
    enum rut_status (*open)(const struct rut_session *session);
    enum rut_status (*process)(const char *message, size_t length, struct rut_error *error);
    enum rut_status (*surface_exists)(const char *surface_id);
    enum rut_status (*send_data_model)(const char *surface_id, int *enabled);
    enum rut_status (*components)(const char *surface_id, char *out, size_t capacity);
    enum rut_status (*data)(const char *surface_id, const char *pointer, char *out, size_t capacity,
                            struct rut_error *error);
};

extern const struct renderer_under_test renderer_under_test;

#endif
