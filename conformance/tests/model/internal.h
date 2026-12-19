#ifndef JUI_CONFORMANCE_TESTS_MODEL_INTERNAL_H
#define JUI_CONFORMANCE_TESTS_MODEL_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "conformance/tests/model/model.h"

VText model_span(const RecordsHeader *header, RecordsSpan span);
uint32_t model_member(Model *model, uint32_t object, const char *key, uint32_t value);
uint32_t model_slot(Model *model, uint32_t slot);
uint32_t model_program(Model *model, const RecordsHeader *header, RecordsSpan span);
VText model_segment(const Model *model);
bool model_next_segment(Model *model, VText path, uint32_t *place);
void model_write(Model *model, uint32_t surface, VText path, uint32_t value);
void model_erase(Model *model, uint32_t surface, VText path);
void model_metadata(Model *model, const RecordsSurfaceMetadata *record);
void model_call(Model *model, const RecordsFunctionCall *record);
void model_result(Model *model, const RecordsFunctionResult *record);
bool model_attribute(uint32_t key);
void model_accessibility(Model *model, uint32_t object, uint32_t key, uint32_t value);

#endif
