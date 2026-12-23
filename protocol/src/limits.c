#include <stddef.h>

#include "protocol/src/internal.h"

static const char depth_message[] = "Global recursion limit exceeded";
static const char tokenizer_message[] = "Malformed JSON or a string over the string cap";
static const char identifier_message[] = "Identifier exceeds the atom caps";
static const char value_message[] = "A property value holds at most 256 values, keys, lists and objects and 16 KiB of text; "
                                    "put a longer list in the data model and bind it with @path";

_Static_assert(records_cap_program_ops == 256 && records_program_pool_bytes == 16 * 1024, "value_message");

const char protocol_limits_key[] = "org_simplesoftware_jui_limits";
const char extension_window_key[] = "org_simplesoftware_jui_window";
const char extension_log_key[] = "org_simplesoftware_jui_log";
const char extension_digest_key[] = "org_simplesoftware_jui_digest";
const char extension_basic_key[] = "org_simplesoftware_jui_basic";

const ProtocolLimit protocol_limits[protocol_limit_count] = {
    [protocol_limit_message_depth] = {"messageDepth", protocol_depth_cap, records_code_recursion_limit_exceeded, depth_message},
    [protocol_limit_string_bytes] = {"stringBytes", json_string_cap, records_code_validation_failed, tokenizer_message},
    [protocol_limit_number_bytes] = {"numberBytes", json_number_cap, records_code_validation_failed, tokenizer_message},
    [protocol_limit_identifier_bytes] = {"identifierBytes", protocol_id_cap, records_code_validation_failed, identifier_message},
    [protocol_limit_key_bytes] = {"propertyKeyBytes", protocol_id_cap, records_code_validation_failed, "Property key exceeds the atom caps"},
    [protocol_limit_component_id_bytes] = {"componentIdBytes", protocol_id_arena_bytes, records_code_validation_failed,
                                               "Component id arena cap reached"},
    [protocol_limit_surfaces] = {"surfaces", records_cap_surface, records_code_validation_failed, "Surface cap reached"},
    [protocol_limit_catalogs] = {"catalogs", records_cap_catalog, records_code_validation_failed, "Catalog cap reached"},
    [protocol_limit_components] = {"components", records_cap_component, records_code_validation_failed, "Component cap reached"},
    [protocol_limit_component_properties] = {"componentProperties", protocol_property_cap, records_code_validation_failed,
                                             "Component property cap reached"},
    [protocol_limit_child_references] = {"childReferences", protocol_edge_cap, records_code_validation_failed, "Component edge cap reached"},
    [protocol_limit_component_depth] = {"componentDepth", protocol_depth_cap, records_code_recursion_limit_exceeded, depth_message},
    [protocol_limit_value_ops] = {"valueOps", records_cap_program_ops, records_code_validation_failed, value_message},
    [protocol_limit_value_bytes] = {"valueBytes", records_program_pool_bytes, records_code_validation_failed, value_message},
    [protocol_limit_message_bytes] = {"messageRecordBytes", protocol_record_outbox_bytes - protocol_record_reserve_bytes,
                                      records_code_validation_failed, "Message exceeds the record outbox"},
    [protocol_limit_data_nodes] = {"dataNodes", protocol_node_cap, records_code_data_error, "Data model node cap reached"},
    [protocol_limit_data_bytes] = {"dataBytes", protocol_value_arena_bytes, records_code_data_error, "Data model arena cap reached"},
    [protocol_limit_data_path_bytes] = {"dataPathBytes", protocol_data_path_cap, records_code_data_error, "Path exceeds the path cap"},
    [protocol_limit_list_index] = {"listIndex", protocol_list_index_cap, records_code_data_error, "List index exceeds the list index cap"},
    [protocol_limit_flat_path_bytes] = {"flatPathBytes", protocol_flat_path_cap, records_code_data_error, "Data path exceeds the flat path cap"},
    [protocol_limit_template_depth] = {"templateDepth", protocol_template_depth_cap, records_code_validation_failed,
                                       "Max recursion depth reached in parse"},
    [protocol_limit_window_length] = {"windowLength", protocol_window_length_cap, records_code_validation_failed,
                                      "juiWindow length exceeds the window cap"},
    [protocol_limit_pending_calls] = {"pendingAgentCalls", protocol_pending_call_cap, records_code_expression_error,
                                      "Too many pending agent function calls"},
};
