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
