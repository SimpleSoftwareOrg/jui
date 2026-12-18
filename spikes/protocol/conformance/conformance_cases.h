#ifndef CONFORMANCE_CASES_H
#define CONFORMANCE_CASES_H

#include <stddef.h>

#include "rut.h"

enum case_status {
    CASE_RUN,
    CASE_SKIPPED,
    CASE_NOT_IMPLEMENTED
};

struct conformance_error {
    const char *category;
    const char *code;
    const char *surface_id;
    const char *path;
};

struct conformance_component {
    const char *id;
    const char *properties;
};

struct conformance_surface {
    const char *id;
    int exists;
    int send_data_model;
    const struct conformance_component *components;
    int component_count;
    const char *data_model;
};

struct conformance_step {
    const char *const *messages;
    size_t message_count;
    const struct conformance_error *error;
    const struct conformance_surface *surfaces;
    size_t surface_count;
};

struct conformance_values {
    const char *const *paths;
    const char *const *values;
};

struct conformance_data_step {
    const char *op;
    const char *path;
    const char *message;
    const char *expect;
    int expect_absent;
    const char *expect_type;
    const struct conformance_error *error;
    const char *const *notified;
    int notified_count;
    const struct conformance_values *values;
    int value_count;
};

struct conformance_case {
    const char *suite;
    const char *name;
    const char *action;
    enum case_status status;
    const char *reason;
    int strict;
    const struct rut_catalog *const *catalogs;
    size_t catalog_count;
    const struct conformance_step *steps;
    const struct conformance_data_step *data_steps;
    size_t step_count;
    const char *initial;
    const char *const *watch;
    size_t watch_count;
};

extern const struct conformance_case conformance_cases[];
extern const size_t conformance_case_count;

#endif
