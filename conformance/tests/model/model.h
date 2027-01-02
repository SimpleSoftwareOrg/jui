#ifndef JUI_CONFORMANCE_TESTS_MODEL_MODEL_H
#define JUI_CONFORMANCE_TESTS_MODEL_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "conformance/tests/tree/tree.h"
#include "records/records.h"

enum {
    model_absent = 0,
    model_found = 1,
    model_forbidden = 2,
    model_segment_bytes = 4096
};

typedef struct {
    VTree tree;
    bool active[records_cap_surface];
    bool send_data_model[records_cap_surface];
    uint32_t surface_name[records_cap_surface];
    uint32_t data_root[records_cap_surface];
    uint32_t metadata[records_cap_surface];
    uint32_t surface_catalog[records_cap_surface];
    uint32_t catalog_name[records_cap_catalog];
    uint32_t owner[records_cap_component];
    uint32_t component[records_cap_component];
    uint32_t stack[records_cap_program_ops];
    uint32_t calls;
    uint32_t results;
    uint32_t depth;
    uint32_t messages;
    uint32_t refused;
    bool told[records_cap_surface];
    uint32_t segment_length;
    uint8_t segment[model_segment_bytes];
} Model;

void model_open(Model *model);
__attribute__((warn_unused_result)) uint32_t model_fold(Model *model, const uint8_t *records, uint32_t length);
__attribute__((warn_unused_result)) uint32_t model_surface(const Model *model, VText ident);
__attribute__((warn_unused_result)) uint32_t model_component(Model *model, uint32_t surface, VText ident);
__attribute__((warn_unused_result)) uint32_t model_component_count(const Model *model, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t model_data(Model *model, uint32_t surface, VText pointer, uint32_t *node);
__attribute__((warn_unused_result)) uint32_t model_program_bytes(Model *model, const uint8_t *program, uint32_t length);

#endif
