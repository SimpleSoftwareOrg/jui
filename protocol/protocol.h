#ifndef JUI_PROTOCOL_PROTOCOL_H
#define JUI_PROTOCOL_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#include "protocol/catalogs/catalogs.h"
#include "protocol/json/json.h"
#include "records/records.h"

enum {
    protocol_record_outbox_bytes = 229376,
    protocol_record_reserve_bytes = 16384,
    protocol_json_outbox_bytes = 49152,
    protocol_answer_cap = 1024,
    protocol_told_bytes = 64,
    protocol_unsent_cap = 8,
    protocol_error_line_bytes = 4096,
    protocol_id_cap = 255,
    protocol_id_room = 256,
    protocol_id_index_slots = 8192,
    protocol_id_arena_bytes = 73728,
    protocol_edge_cap = 8192,
    protocol_node_cap = 4096,
    protocol_value_arena_bytes = 98304,
    protocol_list_index_cap = 4095,
    protocol_data_path_cap = 512,
    protocol_flat_path_cap = 4096,
    protocol_error_path_cap = 256,
    protocol_property_cap = 256,
    protocol_frame_cap = json_depth_cap + 1,
    protocol_special_count = 4,
    protocol_limb_cap = 96,
    protocol_depth_cap = 50,
    protocol_template_depth_cap = 100,
    protocol_window_length_cap = 16777216,
    protocol_walk_cap = protocol_depth_cap + 2,
    protocol_pending_call_cap = 32,
    protocol_action_metadata_cap = 512
};

enum {
    protocol_allow_orphans = 1,
    protocol_allow_dangling = 2,
    protocol_allow_missing_root = 4,
    protocol_allow_cycles = 8,
    protocol_allow_all = protocol_allow_orphans | protocol_allow_dangling | protocol_allow_missing_root
};

typedef struct {
    bool strict;
    const ProtocolCatalog *const *catalogs;
    uint32_t catalog_count;
} ProtocolConfig;

enum {
    protocol_limit_message_depth = 0,
    protocol_limit_string_bytes,
    protocol_limit_number_bytes,
    protocol_limit_identifier_bytes,
    protocol_limit_key_bytes,
    protocol_limit_component_id_bytes,
    protocol_limit_surfaces,
    protocol_limit_catalogs,
    protocol_limit_components,
    protocol_limit_component_properties,
    protocol_limit_child_references,
    protocol_limit_component_depth,
    protocol_limit_value_ops,
    protocol_limit_value_bytes,
    protocol_limit_message_bytes,
    protocol_limit_data_nodes,
    protocol_limit_data_bytes,
    protocol_limit_data_path_bytes,
    protocol_limit_list_index,
    protocol_limit_flat_path_bytes,
    protocol_limit_template_depth,
    protocol_limit_window_length,
    protocol_limit_pending_calls,
    protocol_limit_property_bytes,
    protocol_limit_component_bytes,
    protocol_limit_value_steps,
    protocol_limit_count
};

typedef struct {
    const char *name;
    uint32_t value;
    uint32_t code;
    const char *message;
} ProtocolLimit;

extern const ProtocolLimit protocol_limits[protocol_limit_count];
extern const char protocol_limits_key[];

typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t used;
    uint32_t mark;
} ProtocolArena;

typedef struct {
    uint64_t words[protocol_record_outbox_bytes / sizeof(uint64_t)];
    uint32_t drained;
    uint32_t committed;
    uint32_t used;
    uint32_t limit;
    uint32_t record;
    uint32_t sequence;
    uint32_t messages;
    bool open;
    bool failed;
} ProtocolOutbox;

typedef struct {
    uint8_t bytes[protocol_json_outbox_bytes];
    uint32_t drained;
    uint32_t used;
    bool answering;
    bool left_out;
} ProtocolJsonOut;

typedef struct {
    uint32_t cause;
    uint32_t length;
    bool held;
    uint8_t bytes[protocol_action_metadata_cap];
    JsonTokenizer tokenizer;
} ProtocolActionMetadata;

typedef struct {
    const ProtocolCatalog *const *configured;
    uint32_t configured_count;
    uint32_t count;
    uint32_t announced;
    const ProtocolCatalog *table[records_cap_catalog];
    uint32_t stamp[records_cap_catalog];
    uint32_t name_lengths[records_cap_catalog];
    uint8_t names[records_cap_catalog][protocol_id_room];
} ProtocolCatalogs;

typedef struct {
    uint32_t length;
    bool present;
    uint8_t text[protocol_id_room];
} ProtocolName;

typedef struct {
    bool active[records_cap_surface];
    bool send_data_model[records_cap_surface];
    uint32_t catalog[records_cap_surface];
    uint32_t emptied_at[records_cap_surface];
    uint32_t data_root[records_cap_surface];
    uint32_t id_lengths[records_cap_surface];
    uint8_t ids[records_cap_surface][protocol_id_room];
    ProtocolName lost;
    bool lost_told;
} ProtocolSurfaces;

typedef struct {
    uint16_t index[protocol_id_index_slots];
    uint8_t surface[records_cap_component];
    uint8_t defined[records_cap_component];
    bool weighted[records_cap_component];
    uint8_t catalog[records_cap_component];
    uint16_t type[records_cap_component];
    uint16_t forward[records_cap_component];
    uint16_t first_edge[records_cap_component];
    uint16_t edge_count[records_cap_component];
    uint32_t block[records_cap_component];
    uint32_t stamp[records_cap_component];
    uint32_t defined_stamp[records_cap_component];
    uint32_t free_head;
    uint32_t high_water;
    uint32_t live;
    uint32_t tombstones;
    uint32_t fresh;
    uint8_t arena_bytes[protocol_id_arena_bytes];
    ProtocolArena arena;
    uint32_t renderer_rows;
} ProtocolSlots;

typedef struct {
    uint32_t used;
    uint32_t surface[protocol_pending_call_cap];
    uint32_t cause[protocol_pending_call_cap];
    uint32_t id_lengths[protocol_pending_call_cap];
    uint8_t ids[protocol_pending_call_cap][protocol_id_room];
} ProtocolCalls;

typedef struct {
    uint16_t owner[protocol_edge_cap];
    uint16_t target[protocol_edge_cap];
    uint32_t used;
} ProtocolEdges;

typedef struct {
    uint8_t kind[protocol_node_cap + 1];
    uint16_t parent[protocol_node_cap + 1];
    uint16_t first_child[protocol_node_cap + 1];
    uint16_t last_child[protocol_node_cap + 1];
    uint16_t next_sibling[protocol_node_cap + 1];
    uint16_t child_count[protocol_node_cap + 1];
    uint32_t key_block[protocol_node_cap + 1];
    uint32_t value_block[protocol_node_cap + 1];
    uint32_t window_base[protocol_node_cap + 1];
    uint32_t window_length[protocol_node_cap + 1];
    uint32_t free_head;
    uint32_t high_water;
    uint32_t live;
    uint32_t room_bytes;
    uint8_t arena_bytes[protocol_value_arena_bytes];
    ProtocolArena arena;
} ProtocolData;

typedef struct {
    const char *detail;
    uint32_t count;
    uint32_t start[json_depth_cap];
    uint32_t length[json_depth_cap];
    uint8_t text[protocol_data_path_cap];
} ProtocolPath;

typedef struct {
    uint32_t context;
    uint32_t elements;
    uint32_t members;
    uint32_t node;
    uint32_t pending;
    uint32_t segment_start;
    uint32_t segment_end;
    uint32_t op_start;
    uint32_t current;
    uint32_t special_key[protocol_special_count];
    uint32_t special_end[protocol_special_count];
    bool is_array;
} ProtocolFrame;

typedef struct {
    ProtocolName ident;
    ProtocolName type;
    uint32_t start;
    uint32_t records;
    uint32_t properties;
    uint32_t slot;
    uint32_t catalog_slot;
    uint32_t key_role;
    uint32_t list_start;
    uint32_t entries;
    uint32_t entries_fit;
    bool accessibility;
    bool listing;
    bool binds;
} ProtocolComponent;

typedef struct {
    uint32_t code;
    const char *message;
    uint32_t path_length;
    uint32_t key_start;
    uint8_t path[protocol_error_path_cap];
} ProtocolResult;

typedef struct {
    uint32_t kind;
    uint32_t version;
    uint32_t transaction;
    uint32_t seen;
    uint32_t depth;
    uint32_t surface;
    uint32_t catalog_slot;
    uint32_t catalogs_used;
    uint32_t components;
    uint32_t start;
    uint32_t data_root;
    uint32_t key_path_length;
    uint32_t data_path_length;
    uint32_t window_offset;
    uint32_t window_length;
    uint32_t log_slot;
    uint32_t log_record;
    uint32_t log_count;
    uint32_t answered_input;
    bool active;
    bool failed;
    bool has_version;
    bool has_path;
    bool has_value;
    bool send_data_model;
    bool flat_failed;
    bool has_window;
    bool has_call;
    bool answer;
    bool deferred;
    bool scan_payload;
    bool scan_id;
    bool has_error;
    bool ignored;
    bool late_catalog;
    bool late_place;
    bool log_named;
    bool log_lines;
    bool log_clear;
    bool answered;
    ProtocolName call_id;
    ProtocolName surface_id;
    ProtocolName key;
    ProtocolComponent component;
    ProtocolResult result;
    uint32_t answer_used;
    uint32_t answer_count;
    uint32_t answer_left;
    uint32_t answer_spare;
    uint8_t said[protocol_answer_cap];
    uint8_t key_path[protocol_error_path_cap];
    uint8_t data_path[protocol_data_path_cap];
    ProtocolFrame frames[protocol_frame_cap];
} ProtocolMessage;

typedef struct {
    uint16_t first[records_cap_program_ops];
    uint16_t next[records_cap_program_ops];
    uint16_t parent[records_cap_program_ops];
    uint16_t stack[records_cap_program_ops];
    bool key[records_cap_program_ops];
} ProtocolTree;

typedef struct {
    uint8_t member[records_cap_component];
    uint8_t visit[records_cap_component];
    uint8_t catalog[records_cap_component];
    uint16_t type[records_cap_component];
    uint16_t batch[records_cap_component];
    uint32_t place[records_cap_component];
    uint16_t first[records_cap_component];
    uint16_t count[records_cap_component];
    uint16_t targets[protocol_edge_cap];
    uint16_t stack[protocol_walk_cap];
    uint16_t cursor[protocol_walk_cap];
    uint32_t used;
    uint32_t root;
    uint32_t height;
    uint32_t looked_at;
} ProtocolGraph;

typedef struct {
    uint32_t lengths[protocol_frame_cap + 1];
    uint32_t positions[protocol_frame_cap + 1];
    uint32_t depth;
    uint32_t root;
} ProtocolWalk;

typedef struct {
    uint32_t mode;
    uint32_t depth;
    bool idle;
} ProtocolBatch;

typedef struct {
    uint32_t surface;
    uint32_t kind;
    uint32_t length;
    uint8_t path[protocol_data_path_cap];
} ProtocolShortage;

typedef struct {
    uint32_t bytes;
    uint32_t renderer_bytes;
    uint32_t needed;
    uint32_t free;
    uint16_t parts[records_cap_component + records_cap_surface];
} ProtocolHeld;

typedef struct {
    uint64_t session;
    uint32_t newest;
    bool numbered;
    bool sent;
    bool lost;
    uint32_t unsent_count;
    uint32_t unsent[protocol_unsent_cap];
} ProtocolPress;

typedef struct {
    bool strict;
    bool start_pending;
    uint32_t allowed;
    ProtocolBatch batch;
    uint32_t refused;
    uint32_t errors;
    JsonTokenizer tokenizer;
    ProtocolMessage message;
    ProtocolCatalogs catalogs;
    ProtocolSurfaces surfaces;
    ProtocolCalls calls;
    ProtocolSlots slots;
    ProtocolEdges edges;
    ProtocolData data;
    ProtocolPath path;
    RecordsProgramWriter program;
    RecordsOp scratch[records_cap_program_ops];
    ProtocolTree tree;
    ProtocolWalk walk;
    ProtocolGraph graph;
    uint32_t limbs[protocol_limb_cap];
    uint8_t flat[protocol_flat_path_cap];
    ProtocolOutbox outbox;
    ProtocolJsonOut json;
    ProtocolActionMetadata action_metadata;
    ProtocolPress press;
    ProtocolShortage shortage;
    ProtocolHeld held;
    uint8_t told[protocol_told_bytes];
} Protocol;

__attribute__((warn_unused_result)) ProtocolConfig protocol_config_default(void);
__attribute__((warn_unused_result)) uint32_t protocol_capabilities(const ProtocolConfig *config, uint8_t *out, uint32_t capacity);
void protocol_open(Protocol *protocol, const ProtocolConfig *config);
__attribute__((warn_unused_result)) uint32_t protocol_add_catalogs(Protocol *protocol, const ProtocolCatalog *const *catalogs,
                                                                   uint32_t count);
__attribute__((warn_unused_result)) uint32_t protocol_feed(Protocol *protocol, const uint8_t *bytes, uint32_t length);
void protocol_finish(Protocol *protocol);
__attribute__((warn_unused_result)) bool protocol_idle(const Protocol *protocol);
void protocol_discard(Protocol *protocol);
__attribute__((warn_unused_result)) bool protocol_close_surfaces(Protocol *protocol);
__attribute__((warn_unused_result)) bool protocol_act_lost(Protocol *protocol);
__attribute__((warn_unused_result)) const uint8_t *protocol_records(const Protocol *protocol, uint32_t *length);
void protocol_records_drained(Protocol *protocol, uint32_t length);
__attribute__((warn_unused_result)) uint32_t protocol_receive(Protocol *protocol, const uint8_t *records, uint32_t length);
__attribute__((warn_unused_result)) uint32_t protocol_action_metadata(Protocol *protocol, uint32_t cause, const uint8_t *bytes,
                                                                      uint32_t length);
void protocol_press_session(Protocol *protocol, uint64_t number);
__attribute__((warn_unused_result)) const uint8_t *protocol_json(const Protocol *protocol, uint32_t *length);
void protocol_json_drained(Protocol *protocol, uint32_t length);
__attribute__((warn_unused_result)) uint32_t protocol_data_model(const Protocol *protocol, uint32_t surface, uint8_t *out,
                                                                 uint32_t capacity);

#endif
