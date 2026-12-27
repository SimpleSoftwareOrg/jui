#include <stddef.h>

#include "records/records.h"

const uint64_t records_layout_hash = 0x85225dd4332ebe59ULL;

_Static_assert(sizeof(RecordsHello) == 32, "records.tsv: hello");
_Static_assert(sizeof(RecordsCommit) == 24, "records.tsv: commit");
_Static_assert(sizeof(RecordsCatalog) == 56, "records.tsv: catalog");
_Static_assert(sizeof(RecordsSurfaceCreate) == 48, "records.tsv: surface_create");
_Static_assert(sizeof(RecordsSurfaceDelete) == 24, "records.tsv: surface_delete");
_Static_assert(sizeof(RecordsComponent) == 56, "records.tsv: component");
_Static_assert(sizeof(RecordsProperty) == 64, "records.tsv: property");
_Static_assert(sizeof(RecordsChildren) == 64, "records.tsv: children");
_Static_assert(sizeof(RecordsDataWrite) == 56, "records.tsv: data_write");
_Static_assert(sizeof(RecordsDataDelete) == 32, "records.tsv: data_delete");
_Static_assert(sizeof(RecordsAction) == 64, "records.tsv: action");
_Static_assert(sizeof(RecordsError) == 48, "records.tsv: error");
_Static_assert(sizeof(RecordsPointer) == 56, "records.tsv: pointer");
_Static_assert(sizeof(RecordsKey) == 40, "records.tsv: key");
_Static_assert(sizeof(RecordsText) == 48, "records.tsv: text");
_Static_assert(sizeof(RecordsViewport) == 40, "records.tsv: viewport");
_Static_assert(sizeof(RecordsFrame) == 40, "records.tsv: frame");
_Static_assert(sizeof(RecordsPreferences) == 48, "records.tsv: preferences");
_Static_assert(sizeof(RecordsA11yAction) == 40, "records.tsv: a11y_action");
_Static_assert(sizeof(RecordsFunctionCall) == 40, "records.tsv: function_call");
_Static_assert(sizeof(RecordsFunctionResult) == 48, "records.tsv: function_result");
_Static_assert(sizeof(RecordsSurfaceMetadata) == 32, "records.tsv: surface_metadata");
_Static_assert(sizeof(RecordsAgentCall) == 40, "records.tsv: agent_call");
_Static_assert(sizeof(RecordsRoute) == 32, "records.tsv: route");
_Static_assert(sizeof(RecordsLogAppend) == 48, "records.tsv: log_append");
_Static_assert(sizeof(RecordsOpenUrl) == 24, "records.tsv: open_url");
_Static_assert(sizeof(RecordsAnswered) == 24, "records.tsv: answered");

const RecordsLayout records_layouts[records_kind_count] = {
    [records_kind_hello] = {
        sizeof(RecordsHello), 0, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_commit] = {
        sizeof(RecordsCommit), 1, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_catalog] = {
        sizeof(RecordsCatalog), 1, 3, 1, 0,
        {
            offsetof(RecordsCatalog, catalog_id),
            offsetof(RecordsCatalog, size_hints),
            offsetof(RecordsCatalog, functions)
        },
        {
            offsetof(RecordsCatalog, catalog)
        },
        {records_cap_catalog},
    },
    [records_kind_surface_create] = {
        sizeof(RecordsSurfaceCreate), 1, 2, 2, 0,
        {
            offsetof(RecordsSurfaceCreate, surface_id),
            offsetof(RecordsSurfaceCreate, catalog_id)
        },
        {
            offsetof(RecordsSurfaceCreate, surface),
            offsetof(RecordsSurfaceCreate, catalog)
        },
        {records_cap_surface, records_cap_catalog},
    },
    [records_kind_surface_delete] = {
        sizeof(RecordsSurfaceDelete), 1, 0, 1, 0,
        {0},
        {
            offsetof(RecordsSurfaceDelete, surface)
        },
        {records_cap_surface},
    },
    [records_kind_component] = {
        sizeof(RecordsComponent), 1, 2, 4, 8,
        {
            offsetof(RecordsComponent, component_id),
            offsetof(RecordsComponent, type_name)
        },
        {
            offsetof(RecordsComponent, surface),
            offsetof(RecordsComponent, component),
            offsetof(RecordsComponent, catalog),
            offsetof(RecordsComponent, type)
        },
        {records_cap_surface, records_cap_component, records_cap_catalog, records_cap_type},
    },
    [records_kind_property] = {
        sizeof(RecordsProperty), 1, 2, 3, 4,
        {
            offsetof(RecordsProperty, key_name),
            offsetof(RecordsProperty, text)
        },
        {
            offsetof(RecordsProperty, surface),
            offsetof(RecordsProperty, component),
            offsetof(RecordsProperty, key)
        },
        {records_cap_surface, records_cap_component, records_cap_key},
    },
    [records_kind_children] = {
        sizeof(RecordsChildren), 1, 3, 4, 12,
        {
            offsetof(RecordsChildren, key_name),
            offsetof(RecordsChildren, list),
            offsetof(RecordsChildren, path)
        },
        {
            offsetof(RecordsChildren, surface),
            offsetof(RecordsChildren, component),
            offsetof(RecordsChildren, key),
            offsetof(RecordsChildren, template)
        },
        {records_cap_surface, records_cap_component, records_cap_key, records_cap_component},
    },
    [records_kind_data_write] = {
        sizeof(RecordsDataWrite), 1, 2, 1, 0,
        {
            offsetof(RecordsDataWrite, path),
            offsetof(RecordsDataWrite, text)
        },
        {
            offsetof(RecordsDataWrite, surface)
        },
        {records_cap_surface},
    },
    [records_kind_data_delete] = {
        sizeof(RecordsDataDelete), 1, 1, 1, 0,
        {
            offsetof(RecordsDataDelete, path)
        },
        {
            offsetof(RecordsDataDelete, surface)
        },
        {records_cap_surface},
    },
    [records_kind_action] = {
        sizeof(RecordsAction), 2, 1, 2, 0,
        {
            offsetof(RecordsAction, payload)
        },
        {
            offsetof(RecordsAction, surface),
            offsetof(RecordsAction, component)
        },
        {records_cap_surface, records_cap_component},
    },
    [records_kind_error] = {
        sizeof(RecordsError), 0, 2, 2, 3,
        {
            offsetof(RecordsError, path),
            offsetof(RecordsError, message)
        },
        {
            offsetof(RecordsError, surface),
            offsetof(RecordsError, component)
        },
        {records_cap_surface, records_cap_component},
    },
    [records_kind_pointer] = {
        sizeof(RecordsPointer), 3, 0, 1, 0,
        {0},
        {
            offsetof(RecordsPointer, pointer)
        },
        {records_cap_pointer},
    },
    [records_kind_key] = {
        sizeof(RecordsKey), 3, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_text] = {
        sizeof(RecordsText), 3, 1, 0, 0,
        {
            offsetof(RecordsText, text)
        },
        {0},
        {0},
    },
    [records_kind_viewport] = {
        sizeof(RecordsViewport), 3, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_frame] = {
        sizeof(RecordsFrame), 3, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_preferences] = {
        sizeof(RecordsPreferences), 3, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_a11y_action] = {
        sizeof(RecordsA11yAction), 3, 0, 0, 0,
        {0},
        {0},
        {0},
    },
    [records_kind_function_call] = {
        sizeof(RecordsFunctionCall), 1, 2, 1, 1,
        {
            offsetof(RecordsFunctionCall, call_id),
            offsetof(RecordsFunctionCall, program)
        },
        {
            offsetof(RecordsFunctionCall, surface)
        },
        {records_cap_surface},
    },
    [records_kind_function_result] = {
        sizeof(RecordsFunctionResult), 0, 3, 0, 0,
        {
            offsetof(RecordsFunctionResult, call_id),
            offsetof(RecordsFunctionResult, value),
            offsetof(RecordsFunctionResult, message)
        },
        {0},
        {0},
    },
    [records_kind_surface_metadata] = {
        sizeof(RecordsSurfaceMetadata), 1, 1, 1, 0,
        {
            offsetof(RecordsSurfaceMetadata, metadata)
        },
        {
            offsetof(RecordsSurfaceMetadata, surface)
        },
        {records_cap_surface},
    },
    [records_kind_agent_call] = {
        sizeof(RecordsAgentCall), 2, 2, 1, 0,
        {
            offsetof(RecordsAgentCall, call_id),
            offsetof(RecordsAgentCall, program)
        },
        {
            offsetof(RecordsAgentCall, surface)
        },
        {records_cap_surface},
    },
    [records_kind_route] = {
        sizeof(RecordsRoute), 3, 1, 0, 0,
        {
            offsetof(RecordsRoute, route)
        },
        {0},
        {0},
    },
    [records_kind_log_append] = {
        sizeof(RecordsLogAppend), 1, 1, 2, 0,
        {
            offsetof(RecordsLogAppend, lines)
        },
        {
            offsetof(RecordsLogAppend, surface),
            offsetof(RecordsLogAppend, component)
        },
        {records_cap_surface, records_cap_component},
    },
    [records_kind_open_url] = {
        sizeof(RecordsOpenUrl), 2, 1, 0, 0,
        {
            offsetof(RecordsOpenUrl, url)
        },
        {0},
        {0},
    },
    [records_kind_answered] = {
        sizeof(RecordsAnswered), 1, 0, 0, 0,
        {0},
        {0},
        {0},
    },
};

const RecordsOpShape records_op_shapes[records_op_count] = {
    [records_op_null] = {records_pops_fixed, 0, 1, 0},
    [records_op_true] = {records_pops_fixed, 0, 1, 0},
    [records_op_false] = {records_pops_fixed, 0, 1, 0},
    [records_op_number] = {records_pops_fixed, 0, 1, 2},
    [records_op_string] = {records_pops_fixed, 0, 1, 1},
    [records_op_list] = {records_pops_count, 0, 1, 0},
    [records_op_object] = {records_pops_pairs, 0, 1, 0},
    [records_op_path] = {records_pops_fixed, 0, 1, 1},
    [records_op_call] = {records_pops_fixed, 1, 1, 4},
    [records_op_index] = {records_pops_fixed, 1, 1, 0},
    [records_op_component] = {records_pops_fixed, 0, 1, 3},
    [records_op_concat] = {records_pops_count, 0, 1, 0},
};

const char *const records_code_names[records_code_count] = {
    [records_code_validation_failed] = "VALIDATION_FAILED",
    [records_code_unallowed_parent] = "UNALLOWED_PARENT",
    [records_code_unallowed_child] = "UNALLOWED_CHILD",
    [records_code_integrity_error] = "INTEGRITY_ERROR",
    [records_code_catalog_not_found] = "CATALOG_NOT_FOUND",
    [records_code_catalog_error] = "CATALOG_ERROR",
    [records_code_expression_error] = "EXPRESSION_ERROR",
    [records_code_execution_error] = "EXECUTION_ERROR",
    [records_code_invalid_function_call] = "INVALID_FUNCTION_CALL",
    [records_code_unknown_function] = "UNKNOWN_FUNCTION",
    [records_code_recursion_limit_exceeded] = "RECURSION_LIMIT_EXCEEDED",
    [records_code_data_error] = "DATA_ERROR",
    [records_code_invalid_action] = "INVALID_ACTION",
    [records_code_invalid_reserved_key] = "INVALID_RESERVED_KEY",
    [records_code_unknown_component_type] = "UNKNOWN_COMPONENT_TYPE",
    [records_code_cyclic_reference] = "CYCLIC_REFERENCE",
    [records_code_act_lost] = "ACT_LOST",
};
