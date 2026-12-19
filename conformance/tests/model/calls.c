#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

static bool surface_usable(const Model *model, uint32_t surface) {
    return surface < records_cap_surface && model->active[surface];
}

void model_metadata(Model *model, const RecordsSurfaceMetadata *record) {
    uint32_t value = surface_usable(model, record->surface) ? model_program(model, &record->header, record->metadata) : 0;
    if (value == 0 || model->tree.kind[value] != vtree_object) {
        model->refused++;
        vtree_release(&model->tree, value);
        return;
    }
    vtree_release(&model->tree, model->metadata[record->surface]);
    model->metadata[record->surface] = value;
}

static bool call_usable(const Model *model, const RecordsFunctionCall *record, uint32_t call) {
    bool surface = record->surface == RECORDS_NONE || surface_usable(model, record->surface);
    return surface && call != 0 && vtree_member(&model->tree, call, vtree_cstring("@call")) != 0;
}

void model_call(Model *model, const RecordsFunctionCall *record) {
    VTree *tree = &model->tree;
    uint32_t call = model_program(model, &record->header, record->program);
    if (!call_usable(model, record, call)) {
        model->refused++;
        vtree_release(tree, call);
        return;
    }
    uint32_t request = vtree_add(tree, vtree_object);
    model_member(model, request, "functionCallId", vtree_add_text(tree, vtree_string, model_span(&record->header, record->call_id)));
    if (record->surface != RECORDS_NONE) {
        model_member(model, request, "surfaceId", vtree_add_text(tree, vtree_string, vtree_text(tree, model->surface_name[record->surface])));
    }
    model_member(model, request, "callFunction", call);
    vtree_append(tree, model->calls, request);
}

static uint32_t result_error(Model *model, const RecordsFunctionResult *record) {
    VTree *tree = &model->tree;
    uint32_t error = vtree_add(tree, vtree_object);
    model_member(model, error, "code", vtree_add_text(tree, vtree_string, vtree_cstring(records_code_names[record->code])));
    model_member(model, error, "message", vtree_add_text(tree, vtree_string, model_span(&record->header, record->message)));
    return error;
}

void model_result(Model *model, const RecordsFunctionResult *record) {
    VTree *tree = &model->tree;
    bool known = record->code < records_code_count;
    uint32_t value = known && record->code == 0 ? model_program(model, &record->header, record->value) : 0;
    if (!known || (record->code == 0 && value == 0)) {
        model->refused++;
        return;
    }
    uint32_t answer = vtree_add(tree, vtree_object);
    model_member(model, answer, "functionCallId", vtree_add_text(tree, vtree_string, model_span(&record->header, record->call_id)));
    model_member(model, answer, record->code == 0 ? "value" : "error", record->code == 0 ? value : result_error(model, record));
    vtree_append(tree, model->results, answer);
}
