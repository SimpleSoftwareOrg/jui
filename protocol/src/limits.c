#include <stddef.h>

#include "protocol/src/internal.h"

const char limit_depth[] = "Global recursion limit exceeded; it is 50 levels";
const char limit_string[] = "A string holds at most 8192 bytes";
const char limit_number[] = "A number holds at most 64 bytes";
const char limit_index[] = "A list index is at most 4095";
static const char identifier_message[] = "Identifier exceeds the atom caps";
const char limit_components[] = "All surfaces together hold at most 512 components; show repeated items with a template";
const char limit_data[] = "The data models hold at most 2047 values and 32768 bytes of keys and strings on all surfaces together; "
                          "send a long list in parts with juiWindow";
const char limit_properties[] = "All surfaces together hold at most 81920 bytes of component properties; show repeated items with a template";
const char limit_component[] = "One component holds at most 16384 bytes of properties; put a long text in the data model and bind it with @path";
const char limit_value[] = "A property value holds at most 256 values, keys, lists and objects at once, 768 steps and 16 KiB of text";
const char limit_window_length[] = "juiWindow length exceeds the window cap";
const char limit_pending_calls[] = "Too many pending agent function calls";
const char limit_message[] = "One message becomes at most 212992 bytes of records; send less at once, and a long list in parts with juiWindow";

_Static_assert(protocol_depth_cap == 50, "limit_depth");
_Static_assert(json_string_cap == 8192 && json_number_cap == 64, "limit_string");
_Static_assert(protocol_list_index_cap == 4095, "limit_index");
_Static_assert(records_cap_component_row == 512, "limit_components");
_Static_assert(records_cap_data_node == 2047 && records_cap_data_bytes == 32768, "limit_data");
_Static_assert(records_cap_property_bytes == 81920, "limit_properties");
_Static_assert(records_cap_component_bytes == 16384, "limit_component");
_Static_assert(protocol_record_outbox_bytes - protocol_record_reserve_bytes == 212992, "limit_message");
_Static_assert(records_cap_program_ops == 768 && records_program_values == 256 && records_program_pool_bytes == 16 * 1024, "limit_value");

const char protocol_limits_key[] = "org_simplesoftware_jui_limits";
const char extension_window_key[] = "org_simplesoftware_jui_window";
const char extension_log_key[] = "org_simplesoftware_jui_log";
const char extension_digest_key[] = "org_simplesoftware_jui_digest";
const char extension_press_key[] = "org_simplesoftware_jui_press";
const char extension_answered_key[] = "org_simplesoftware_jui_answered";
const char extension_basic_key[] = "org_simplesoftware_jui_basic";

const ProtocolLimit protocol_limits[protocol_limit_count] = {
    [protocol_limit_message_depth] = {"messageDepth", protocol_depth_cap, records_code_recursion_limit_exceeded, limit_depth},
    [protocol_limit_string_bytes] = {"stringBytes", json_string_cap, records_code_validation_failed, limit_string},
    [protocol_limit_number_bytes] = {"numberBytes", json_number_cap, records_code_validation_failed, limit_number},
    [protocol_limit_identifier_bytes] = {"identifierBytes", protocol_id_cap, records_code_validation_failed, identifier_message},
    [protocol_limit_key_bytes] = {"propertyKeyBytes", protocol_id_cap, records_code_validation_failed, "Property key exceeds the atom caps"},
    [protocol_limit_component_id_bytes] = {"componentIdBytes", protocol_id_arena_bytes, records_code_validation_failed,
                                               "Component id arena cap reached"},
    [protocol_limit_surfaces] = {"surfaces", records_cap_surface, records_code_validation_failed, "Surface cap reached"},
    [protocol_limit_catalogs] = {"catalogs", records_cap_catalog, records_code_validation_failed, "Catalog cap reached"},
    [protocol_limit_components] = {"components", records_cap_component_row, records_code_validation_failed, limit_components},
    [protocol_limit_component_properties] = {"componentProperties", protocol_property_cap, records_code_validation_failed,
                                             "Component property cap reached"},
    [protocol_limit_child_references] = {"childReferences", protocol_edge_cap, records_code_validation_failed, "Component edge cap reached"},
    [protocol_limit_component_depth] = {"componentDepth", protocol_depth_cap, records_code_recursion_limit_exceeded, limit_depth},
    [protocol_limit_value_ops] = {"valueOps", records_program_values, records_code_validation_failed, limit_value},
    [protocol_limit_value_steps] = {"valueSteps", records_cap_program_ops, records_code_validation_failed, limit_value},
    [protocol_limit_value_bytes] = {"valueBytes", records_program_pool_bytes, records_code_validation_failed, limit_value},
    [protocol_limit_message_bytes] = {"messageRecordBytes", protocol_record_outbox_bytes - protocol_record_reserve_bytes,
                                      records_code_validation_failed, limit_message},
    [protocol_limit_data_nodes] = {"dataNodes", records_cap_data_node, records_code_data_error, limit_data},
    [protocol_limit_data_bytes] = {"dataBytes", records_cap_data_bytes, records_code_data_error, limit_data},
    [protocol_limit_data_path_bytes] = {"dataPathBytes", protocol_data_path_cap, records_code_data_error, "Path exceeds the path cap"},
    [protocol_limit_list_index] = {"listIndex", protocol_list_index_cap, records_code_data_error, limit_index},
    [protocol_limit_flat_path_bytes] = {"flatPathBytes", protocol_flat_path_cap, records_code_data_error, "Data path exceeds the flat path cap"},
    [protocol_limit_template_depth] = {"templateDepth", protocol_template_depth_cap, records_code_validation_failed,
                                       "Max recursion depth reached in parse"},
    [protocol_limit_window_length] = {"windowLength", protocol_window_length_cap, records_code_validation_failed, limit_window_length},
    [protocol_limit_pending_calls] = {"pendingAgentCalls", protocol_pending_call_cap, records_code_expression_error, limit_pending_calls},
    [protocol_limit_property_bytes] = {"propertyBytes", records_cap_property_bytes, records_code_validation_failed, limit_properties},
    [protocol_limit_component_bytes] = {"componentBytes", records_cap_component_bytes, records_code_validation_failed, limit_component},
};
