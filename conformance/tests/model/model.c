#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

void model_open(Model *model) {
    vtree_open(&model->tree);
    memset(model->active, 0, sizeof model->active);
    memset(model->send_data_model, 0, sizeof model->send_data_model);
    memset(model->told, 0, sizeof model->told);
    memset(model->surface_name, 0, sizeof model->surface_name);
    memset(model->data_root, 0, sizeof model->data_root);
    memset(model->metadata, 0, sizeof model->metadata);
    memset(model->catalog_name, 0, sizeof model->catalog_name);
    memset(model->component, 0, sizeof model->component);
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        model->owner[slot] = RECORDS_NONE;
    }
    model->calls = vtree_add(&model->tree, vtree_array);
    model->results = vtree_add(&model->tree, vtree_array);
    model->depth = 0;
    model->messages = 0;
    model->refused = 0;
    model->segment_length = 0;
}

VText model_span(const RecordsHeader *header, RecordsSpan span) {
    VText text = {records_span_bytes(header, span), span.length};
    return text;
}

uint32_t model_member(Model *model, uint32_t object, const char *key, uint32_t value) {
    vtree_set_key(&model->tree, value, vtree_cstring(key));
    vtree_put(&model->tree, object, value);
    return value;
}

static void drop_component(Model *model, uint32_t slot) {
    vtree_release(&model->tree, model->component[slot]);
    model->component[slot] = 0;
    model->owner[slot] = RECORDS_NONE;
}

static void catalog_record(Model *model, const RecordsCatalog *record) {
    if (record->catalog >= records_cap_catalog) {
        model->refused++;
        return;
    }
    vtree_release(&model->tree, model->catalog_name[record->catalog]);
    model->catalog_name[record->catalog] = vtree_add_text(&model->tree, vtree_string, model_span(&record->header, record->catalog_id));
}

static void surface_create(Model *model, const RecordsSurfaceCreate *record) {
    uint32_t surface = record->surface;
    VTree *tree = &model->tree;
    vtree_release(tree, model->surface_name[surface]);
    vtree_release(tree, model->data_root[surface]);
    vtree_release(tree, model->metadata[surface]);
    model->metadata[surface] = 0;
    model->active[surface] = true;
    model->told[surface] = false;
    model->send_data_model[surface] = (record->flags & records_surface_send_data_model) != 0;
    model->surface_catalog[surface] = record->catalog;
    model->surface_name[surface] = vtree_add_text(tree, vtree_string, model_span(&record->header, record->surface_id));
    model->data_root[surface] = vtree_add(tree, vtree_object);
}

static void surface_delete(Model *model, const RecordsSurfaceDelete *record) {
    uint32_t surface = record->surface;
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        if (model->owner[slot] == surface) {
            drop_component(model, slot);
        }
    }
    vtree_release(&model->tree, model->surface_name[surface]);
    vtree_release(&model->tree, model->data_root[surface]);
    vtree_release(&model->tree, model->metadata[surface]);
    model->surface_name[surface] = 0;
    model->data_root[surface] = 0;
    model->metadata[surface] = 0;
    model->active[surface] = false;
    model->send_data_model[surface] = false;
}

static void component_record(Model *model, const RecordsComponent *record) {
    uint32_t slot = record->component;
    VTree *tree = &model->tree;
    drop_component(model, slot);
    uint32_t object = vtree_add(tree, vtree_object);
    model->component[slot] = object;
    model->owner[slot] = record->surface;
    model_member(model, object, "id", vtree_add_text(tree, vtree_string, model_span(&record->header, record->component_id)));
    model_member(model, object, "component", vtree_add_text(tree, vtree_string, model_span(&record->header, record->type_name)));
    bool own = record->surface < records_cap_surface && record->catalog != model->surface_catalog[record->surface];
    if (own && record->catalog < records_cap_catalog && model->catalog_name[record->catalog] != 0) {
        VText catalog = vtree_text(tree, model->catalog_name[record->catalog]);
        model_member(model, object, "@catalogId", vtree_add_text(tree, vtree_string, catalog));
    }
}

static uint32_t plain_value(Model *model, uint32_t value, double number, VText text) {
    VTree *tree = &model->tree;
    switch (value) {
    case records_value_boolean:
        return vtree_add(tree, number != 0.0 ? vtree_true : vtree_false);
    case records_value_number:
        return vtree_add_number(tree, number);
    case records_value_string:
        return vtree_add_text(tree, vtree_string, text);
    case records_value_object:
        return vtree_add(tree, vtree_object);
    case records_value_array:
        return vtree_add(tree, vtree_array);
    default:
        return vtree_add(tree, vtree_null);
    }
}

static uint32_t rewrap_event(Model *model, uint32_t event) {
    if (event == 0) {
        return 0;
    }
    uint32_t action = vtree_add(&model->tree, vtree_object);
    model_member(model, action, "event", event);
    return action;
}

static uint32_t property_value(Model *model, const RecordsProperty *record) {
    if (record->value != records_value_program) {
        return plain_value(model, record->value, record->number, model_span(&record->header, record->text));
    }
    uint32_t value = model_program(model, &record->header, record->text);
    return (record->flags & records_property_event) != 0 ? rewrap_event(model, value) : value;
}

static void property_record(Model *model, const RecordsProperty *record) {
    uint32_t object = model->component[record->component];
    uint32_t value = property_value(model, record);
    if (object == 0 || value == 0) {
        model->refused++;
        vtree_release(&model->tree, value);
        return;
    }
    if (model_attribute(record->key)) {
        model_accessibility(model, object, record->key, value);
        return;
    }
    vtree_set_key(&model->tree, value, model_span(&record->header, record->key_name));
    vtree_put(&model->tree, object, value);
}

static uint32_t child_list(Model *model, const RecordsChildren *record) {
    uint32_t list = vtree_add(&model->tree, vtree_array);
    uint32_t child = 0;
    for (uint32_t position = 0; records_child(record, position, &child); position++) {
        vtree_append(&model->tree, list, model_slot(model, child));
    }
    return list;
}

static uint32_t children_value(Model *model, const RecordsChildren *record) {
    VText key = model_span(&record->header, record->key_name);
    uint32_t child = 0;
    if (record->template != RECORDS_NONE) {
        uint32_t object = vtree_add(&model->tree, vtree_object);
        model_member(model, object, "componentId", model_slot(model, record->template));
        model_member(model, object, "path", vtree_add_text(&model->tree, vtree_string, model_span(&record->header, record->path)));
        return object;
    }
    if (vtree_same_text(key, vtree_cstring("child")) && record->count == 1 && records_child(record, 0, &child)) {
        return model_slot(model, child);
    }
    return child_list(model, record);
}

static bool nested_location(VText key) {
    return key.length > 0 && memchr(key.bytes, '/', key.length) != NULL;
}

static void children_record(Model *model, const RecordsChildren *record) {
    if (nested_location(model_span(&record->header, record->key_name))) {
        return;
    }
    uint32_t object = model->component[record->component];
    uint32_t value = children_value(model, record);
    if (object == 0 || value == 0) {
        model->refused++;
        vtree_release(&model->tree, value);
        return;
    }
    vtree_set_key(&model->tree, value, model_span(&record->header, record->key_name));
    vtree_put(&model->tree, object, value);
}

static void data_write(Model *model, const RecordsDataWrite *record) {
    VText text = model_span(&record->header, record->text);
    uint32_t value = 0;
    if (record->value == records_value_program) {
        value = model_program(model, &record->header, record->text);
    } else {
        value = plain_value(model, record->value, record->number, text);
    }
    model_write(model, record->surface, model_span(&record->header, record->path), value);
}

static void data_delete(Model *model, const RecordsDataDelete *record) {
    model_erase(model, record->surface, model_span(&record->header, record->path));
}

static void hello_record(Model *model, const RecordsHello *record) {
    model->refused += records_hello_matches(record) ? 0 : 1;
}

static void commit_record(Model *model) {
    model->messages++;
}

static void error_record(Model *model, const RecordsError *record) {
    uint32_t surface = record->surface;
    bool lost_act = record->code == records_code_act_lost;
    if (lost_act) {
        model->refused += surface == RECORDS_NONE ? 0 : 1;
        return;
    }
    if (surface >= records_cap_surface || !model->active[surface] || (record->code == 0 && !model->told[surface])) {
        model->refused++;
        return;
    }
    model->told[surface] = record->code != 0;
}

static bool header_kind(Model *model, const void *view, uint32_t kind) {
    switch (kind) {
    case records_kind_hello:
        hello_record(model, view);
        return true;
    case records_kind_commit:
        commit_record(model);
        return true;
    case records_kind_catalog:
        catalog_record(model, view);
        return true;
    case records_kind_error:
        error_record(model, view);
        return true;
    case records_kind_answered:
        return true;
    default:
        return false;
    }
}

static bool surface_kind(Model *model, const void *view, uint32_t kind) {
    if (kind == records_kind_surface_create) {
        surface_create(model, view);
    } else if (kind == records_kind_surface_delete) {
        surface_delete(model, view);
    } else if (kind == records_kind_data_write) {
        data_write(model, view);
    } else if (kind == records_kind_data_delete) {
        data_delete(model, view);
    } else {
        return false;
    }
    return true;
}

static bool content_kind(Model *model, const void *view, uint32_t kind) {
    switch (kind) {
    case records_kind_component:
        component_record(model, view);
        return true;
    case records_kind_property:
        property_record(model, view);
        return true;
    case records_kind_children:
        children_record(model, view);
        return true;
    default:
        return false;
    }
}

static bool request_kind(Model *model, const void *view, uint32_t kind) {
    if (kind == records_kind_surface_metadata) {
        model_metadata(model, view);
    } else if (kind == records_kind_function_call) {
        model_call(model, view);
    } else if (kind == records_kind_function_result) {
        model_result(model, view);
    } else {
        return false;
    }
    return true;
}

static bool surface_valid(const Model *model, const void *view, uint32_t kind) {
    const RecordsSurfaceDelete *record = view;
    bool creates = kind == records_kind_surface_create;
    return record->surface < records_cap_surface && (creates || model->active[record->surface]);
}

static void apply(Model *model, const void *view) {
    const RecordsHeader *header = view;
    uint32_t kind = header->kind;
    bool surfaced = kind >= records_kind_surface_create && kind <= records_kind_data_delete;
    if (surfaced && !surface_valid(model, view, kind)) {
        model->refused++;
        return;
    }
    if (!header_kind(model, view, kind) && !surface_kind(model, view, kind) && !content_kind(model, view, kind) &&
        !request_kind(model, view, kind)) {
        model->refused++;
    }
}

uint32_t model_fold(Model *model, const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (place < length) {
        uint32_t size = records_check(records + place, length - place);
        if (size == 0) {
            model->refused++;
            return place;
        }
        apply(model, records + place);
        place += size;
    }
    return place;
}

uint32_t model_surface(const Model *model, VText ident) {
    for (uint32_t surface = 0; surface < records_cap_surface; surface++) {
        if (model->active[surface] && vtree_same_text(vtree_text(&model->tree, model->surface_name[surface]), ident)) {
            return surface;
        }
    }
    return RECORDS_NONE;
}
