#ifndef JUI_PROTOCOL_SRC_INTERNAL_H
#define JUI_PROTOCOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "protocol/protocol.h"

enum {
    context_envelope = 1,
    context_payload = 2,
    context_component_list = 3,
    context_component = 4,
    context_value = 5,
    context_data = 6,
    context_skip = 9,
    context_window = 10,
    context_accessibility = 11,
    context_log = 12
};

enum {
    slot_none = 0,
    slot_version = 1,
    slot_kind = 2,
    slot_surface_id = 3,
    slot_catalog_id = 4,
    slot_send_data_model = 5,
    slot_components = 6,
    slot_data_model = 7,
    slot_metadata = 8,
    slot_extensions = 9,
    slot_path = 10,
    slot_value = 11,
    slot_component_id = 12,
    slot_component_type = 13,
    slot_component_catalog = 14,
    slot_property = 15,
    slot_skip = 16,
    slot_window = 17,
    slot_offset = 18,
    slot_length = 19,
    slot_call_id = 20,
    slot_call_function = 21,
    slot_messages = 22,
    slot_response_value = 23,
    slot_response_error = 24,
    slot_log_component = 25,
    slot_lines = 26,
    slot_log_clear = 27,
    slot_answered_press = 28
};

enum { batch_none = 0, batch_open = 1, batch_closed = 2 };

enum {
    message_none = 0,
    message_create_surface = 1,
    message_update_components = 2,
    message_update_data_model = 3,
    message_delete_surface = 4,
    message_call_renderer_function = 5,
    message_agent_function_response = 6,
    message_append_log = 7,
    message_answered = 8,
    message_kind_count = 9
};

enum {
    special_path = 0,
    special_call = 1,
    special_args = 2,
    special_catalog = 3,
    special_none = protocol_special_count
};

enum {
    role_plain = 0,
    role_child = 1,
    role_children = 2,
    role_metadata = 3,
    role_accessibility = 4,
    role_action = 5,
    role_second_action = 6
};

enum {
    surface_pending = records_cap_surface,
    surface_free = records_cap_surface + 1
};

enum {
    node_free = 0,
    node_null = 1,
    node_true = 2,
    node_false = 3,
    node_number = 4,
    node_string = 5,
    node_object = 6,
    node_array = 7
};

enum { arena_ids = 0, arena_values = 1 };

enum {
    shape_null = 0,
    shape_string = 1,
    shape_number = 2,
    shape_boolean = 3,
    shape_dynamic = 4,
    shape_object = 5,
    shape_list = 6,
    shape_children = 7,
    shape_path = 8
};

enum { index_valid = 0, index_invalid = 1, index_too_large = 2, index_outside = 3 };

enum { number_bias = 1024 };

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} ProtocolText;

typedef struct {
    uint32_t code;
    const ProtocolText *surface;
    ProtocolText path;
    ProtocolText message;
} ProtocolError;

typedef struct {
    uint32_t index;
    ProtocolText component;
    ProtocolText key;
    uint32_t item;
} ProtocolPlace;
typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t used;
    bool failed;
} ProtocolWriter;

typedef struct {
    uint32_t key;
    uint32_t value;
    uint32_t start;
} OpMember;

typedef struct {
    const ProtocolCatalog *catalog;
    const CatalogType *entry;
} CatalogScope;

enum { tree_none = UINT16_MAX };

typedef struct {
    const uint8_t *program;
    uint32_t length;
    uint32_t count;
    uint16_t *first;
    uint16_t *next;
    uint16_t *parent;
    uint16_t *stack;
    bool *key;
    uint32_t *limbs;
    const RecordsOp *ops;
} ConstantTree;

__attribute__((warn_unused_result)) uint32_t arena_put(ProtocolArena *arena, const uint8_t *text, uint32_t length, uint32_t owner);
__attribute__((warn_unused_result)) uint32_t arena_next(const ProtocolArena *arena, uint32_t block, uint32_t *owner);
__attribute__((warn_unused_result)) uint32_t arena_move(ProtocolArena *arena, uint32_t block, uint32_t write);
void arena_compact(Protocol *protocol, uint32_t which);
__attribute__((warn_unused_result)) uint32_t arena_store(Protocol *protocol, uint32_t which, const ProtocolText *text, uint32_t owner);

__attribute__((warn_unused_result)) void *outbox_start(ProtocolOutbox *outbox, uint32_t kind);
__attribute__((warn_unused_result)) uint32_t outbox_align(ProtocolOutbox *outbox);
__attribute__((warn_unused_result)) bool outbox_append(ProtocolOutbox *outbox, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint8_t *outbox_cursor(ProtocolOutbox *outbox, uint32_t *room);
__attribute__((warn_unused_result)) RecordsSpan outbox_tail(ProtocolOutbox *outbox, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool outbox_finish(ProtocolOutbox *outbox);
void outbox_rotate(ProtocolOutbox *outbox, uint32_t start, uint32_t middle);

void writer_raw(ProtocolWriter *writer, const void *bytes, uint32_t length);
void writer_text(ProtocolWriter *writer, const char *text);
void writer_unsigned(ProtocolWriter *writer, uint64_t value, uint32_t width);
void writer_string(ProtocolWriter *writer, const uint8_t *text, uint32_t length);
void writer_member(ProtocolWriter *writer, const char *name, bool first);
void writer_number(ProtocolWriter *writer, double value, uint32_t *limbs);
void writer_timestamp(ProtocolWriter *writer, uint64_t milliseconds);
void writer_hex(ProtocolWriter *writer, uint64_t value);

__attribute__((warn_unused_result)) double number_parse(const ProtocolText *text);
__attribute__((warn_unused_result)) bool number_literal_valid(const ProtocolText *text);

void slots_open(ProtocolSlots *slots);
__attribute__((warn_unused_result)) uint32_t hash_text(uint32_t hash, const ProtocolText *text);
__attribute__((warn_unused_result)) uint32_t slot_find(const Protocol *protocol, uint32_t surface, const ProtocolText *text);
__attribute__((warn_unused_result)) uint32_t slot_intern(Protocol *protocol, uint32_t surface, const ProtocolText *text);
void slot_release(Protocol *protocol, uint32_t slot);
void slot_rollback(Protocol *protocol);
void slot_resolve_pending(Protocol *protocol, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t slot_settled(const Protocol *protocol);
void slot_apply_pending(Protocol *protocol, uint32_t surface);
void slot_free_surface(Protocol *protocol, uint32_t surface);

__attribute__((warn_unused_result)) ProtocolText catalog_name(const Protocol *protocol, uint32_t slot);
__attribute__((warn_unused_result)) bool catalog_configured(const Protocol *protocol, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t catalog_add(Protocol *protocol, const ProtocolText *text);
__attribute__((warn_unused_result)) ProtocolText catalog_text(const ProtocolCatalog *catalog, uint32_t offset);
__attribute__((warn_unused_result)) bool catalog_usable(const Protocol *protocol, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t catalog_type(const ProtocolCatalog *catalog, const ProtocolText *type);
__attribute__((warn_unused_result)) uint32_t catalog_function(const ProtocolCatalog *catalog, const ProtocolText *name);
__attribute__((warn_unused_result)) uint32_t catalog_member(const ProtocolCatalog *catalog, uint32_t first, uint32_t count,
                                                            const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t catalog_listed_at(const ProtocolCatalog *catalog, uint32_t first, uint32_t count,
                                                               const ProtocolText *text);
__attribute__((warn_unused_result)) bool catalog_announce(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t location_kind(const CatalogScope *scope, const ProtocolText *pointer);
__attribute__((warn_unused_result)) bool location_nested(const CatalogScope *scope, uint32_t key);
__attribute__((warn_unused_result)) bool location_is_nested(const ProtocolText *pointer);

__attribute__((warn_unused_result)) uint32_t surface_find(const Protocol *protocol, const ProtocolName *name);
__attribute__((warn_unused_result)) uint32_t surface_vacant(const Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t surface_from(const Protocol *protocol, uint32_t first);
void surface_activate(Protocol *protocol, uint32_t slot, uint32_t data_root);
void surface_destroy(Protocol *protocol, uint32_t slot);

__attribute__((warn_unused_result)) bool edges_room(Protocol *protocol, uint32_t needed);
void edges_add(Protocol *protocol, uint32_t slot, uint32_t target);

void nodes_open(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t node_allocate(Protocol *protocol, uint32_t kind);
void node_append_child(Protocol *protocol, uint32_t parent, uint32_t child);
void node_unlink(Protocol *protocol, uint32_t child);
void node_free_tree(Protocol *protocol, uint32_t root);
void node_replace(Protocol *protocol, uint32_t old_node, uint32_t new_node);
__attribute__((warn_unused_result)) uint32_t node_member(const Protocol *protocol, uint32_t object, const ProtocolText *key);
__attribute__((warn_unused_result)) bool node_set_text(Protocol *protocol, uint32_t node, const ProtocolText *text, bool is_value);

typedef struct {
    uint32_t nodes;
    uint32_t bytes;
} ProtocolRoom;

__attribute__((warn_unused_result)) uint32_t room_node(const Protocol *protocol, uint32_t node);
__attribute__((warn_unused_result)) bool room_enough(const Protocol *protocol, uint32_t replaced, const ProtocolRoom *more);

void shortage_begin(Protocol *protocol, uint32_t code, const char *text);
__attribute__((warn_unused_result)) bool shortage_over(const Protocol *protocol);
__attribute__((warn_unused_result)) bool shortage_tell(Protocol *protocol, uint32_t code);

__attribute__((warn_unused_result)) uint32_t path_parse(Protocol *protocol, const ProtocolText *source);
__attribute__((warn_unused_result)) bool segment_numeric(const Protocol *protocol, uint32_t segment);
__attribute__((warn_unused_result)) uint32_t text_index(const ProtocolText *text, uint32_t *value);
__attribute__((warn_unused_result)) uint32_t segment_position(const Protocol *protocol, uint32_t array, uint32_t segment,
                                                              uint32_t *position);
__attribute__((warn_unused_result)) uint32_t lookup_child(const Protocol *protocol, uint32_t node, uint32_t segment);
__attribute__((warn_unused_result)) uint32_t array_index(Protocol *protocol, uint32_t array, uint32_t segment, uint32_t *index);
__attribute__((warn_unused_result)) uint32_t step_existing(Protocol *protocol, uint32_t cursor, uint32_t segment, uint32_t *child);
__attribute__((warn_unused_result)) uint32_t walk_existing(Protocol *protocol, uint32_t *cursor, uint32_t *segment);
__attribute__((warn_unused_result)) uint32_t data_plan(Protocol *protocol, uint32_t cursor, uint32_t first);
void data_apply(Protocol *protocol, uint32_t *root, uint32_t value);
__attribute__((warn_unused_result)) uint32_t flat_escaped(Protocol *protocol, uint32_t place, const ProtocolText *segment);
__attribute__((warn_unused_result)) uint32_t flat_index(Protocol *protocol, uint32_t place, uint32_t index);
__attribute__((warn_unused_result)) bool flat_tree(Protocol *protocol, uint32_t root, uint32_t path_length);
__attribute__((warn_unused_result)) bool flat_update(Protocol *protocol, uint32_t root, uint32_t value);

extern const char limit_depth[];
extern const char limit_string[];
extern const char limit_number[];
extern const char limit_index[];
extern const char limit_components[];
extern const char limit_data[];
extern const char limit_properties[];
extern const char limit_component[];
extern const char limit_value[];
extern const char limit_window_length[];
extern const char limit_pending_calls[];
extern const char limit_message[];
extern const char extension_window_key[];
extern const char extension_log_key[];
extern const char extension_digest_key[];
extern const char extension_press_key[];
extern const char extension_answered_key[];
extern const char extension_basic_key[];

__attribute__((warn_unused_result)) bool text_is(const ProtocolText *text, const char *expected);
__attribute__((warn_unused_result)) bool name_set(ProtocolName *name, const ProtocolText *text);

__attribute__((warn_unused_result)) uint32_t protocol_fail(Protocol *protocol, uint32_t code, const char *message);
__attribute__((warn_unused_result)) uint32_t protocol_fail_value(Protocol *protocol, uint32_t code, const char *message,
                                                                 const ProtocolText *argument);
__attribute__((warn_unused_result)) uint32_t protocol_fail_at(Protocol *protocol, uint32_t code, const char *message,
                                                              const ProtocolText *path);
__attribute__((warn_unused_result)) uint32_t protocol_fail_component(Protocol *protocol, uint32_t code, const char *message,
                                                                     const char *field);
__attribute__((warn_unused_result)) uint32_t protocol_fail_place(Protocol *protocol, uint32_t code, const char *message,
                                                                 const ProtocolPlace *place);
__attribute__((warn_unused_result)) uint32_t protocol_fail_here(Protocol *protocol);
void protocol_tell(Protocol *protocol);
void place_member(Protocol *protocol, const ProtocolPlace *place, const ProtocolText *member);
void place_path(Protocol *protocol, const ProtocolPlace *place);
void path_set_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) bool json_room(Protocol *protocol, uint32_t needed);
__attribute__((warn_unused_result)) bool json_error_text(Protocol *protocol, const ProtocolError *error);
__attribute__((warn_unused_result)) bool json_error_synced(Protocol *protocol, const ProtocolError *error);
void line_open(ProtocolWriter *writer, const Protocol *protocol);
void line_close(ProtocolWriter *writer, const Protocol *protocol);

__attribute__((warn_unused_result)) ProtocolFrame *frame_push(Protocol *protocol, uint32_t context, bool is_array);
__attribute__((warn_unused_result)) uint32_t skip_value(Protocol *protocol, uint32_t kind);

__attribute__((warn_unused_result)) uint32_t envelope_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t envelope_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t payload_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t payload_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);

__attribute__((warn_unused_result)) uint32_t component_begin(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t component_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t component_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t component_end(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t property_finish(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t property_plain(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t children_convert(Protocol *protocol, bool *converted);
__attribute__((warn_unused_result)) uint32_t children_single(Protocol *protocol, const ProtocolText *text);
__attribute__((warn_unused_result)) uint32_t list_begin(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) bool list_keeps(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t list_item(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t list_close(Protocol *protocol, const ProtocolFrame *frame);
__attribute__((warn_unused_result)) uint32_t component_intern(Protocol *protocol, const ProtocolText *text, uint32_t *slot);
__attribute__((warn_unused_result)) bool component_key_taken(const Protocol *protocol, const ProtocolText *key);
__attribute__((warn_unused_result)) RecordsProperty *property_start(Protocol *protocol, uint32_t value);
__attribute__((warn_unused_result)) uint32_t property_done(Protocol *protocol);

__attribute__((warn_unused_result)) uint32_t accessibility_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t accessibility_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t accessibility_finish(Protocol *protocol);

__attribute__((warn_unused_result)) uint32_t program_begin(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t program_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t program_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t program_close(Protocol *protocol, ProtocolFrame *frame);
void program_scalar(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t program_reduce_call(Protocol *protocol, ProtocolFrame *frame);

__attribute__((warn_unused_result)) uint32_t op_subtree_start(const RecordsOp *ops, uint32_t end);
__attribute__((warn_unused_result)) OpMember op_member_previous(const RecordsOp *ops, const OpMember *after);
__attribute__((warn_unused_result)) bool program_load(Protocol *protocol, const uint8_t *blob, uint32_t length);

__attribute__((warn_unused_result)) const CatalogType *component_entry(const Protocol *protocol, uint32_t slot,
                                                                       const ProtocolCatalog **catalog);
__attribute__((warn_unused_result)) bool legacy_catalog(const Protocol *protocol, const ProtocolText *key);
__attribute__((warn_unused_result)) const char *legacy_envelope(const Protocol *protocol, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t metadata_check(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t metadata_finish(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t program_store(Protocol *protocol, RecordsSpan *span);
__attribute__((warn_unused_result)) uint32_t function_resolve(Protocol *protocol, const ProtocolText *name, uint32_t count,
                                                              RecordsOp *call);
__attribute__((warn_unused_result)) uint32_t late_calls(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t references_convert(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t references_nested(Protocol *protocol, uint32_t place, const CatalogScope *scope, uint32_t key);

enum { xid_none = 0, xid_continue = 1, xid_start = 2 };

extern const uint32_t xid_runs;
extern const uint8_t xid_steps[];
__attribute__((warn_unused_result)) uint32_t xid_class(const uint8_t *bytes, uint32_t length, uint32_t *size);
__attribute__((warn_unused_result)) bool xid_identifier(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t template_compile(Protocol *protocol, const RecordsOp *string, uint32_t catalog);

__attribute__((warn_unused_result)) uint32_t data_begin(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t data_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t data_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t window_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t window_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t window_apply(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t log_message_value(Protocol *protocol, const ProtocolFrame *frame, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t log_message_line(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t log_message_close(Protocol *protocol);

__attribute__((warn_unused_result)) uint32_t commit_version_one(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t commit_message(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t validate_components(Protocol *protocol, uint32_t surface_catalog);
__attribute__((warn_unused_result)) uint32_t shape_of_op(uint32_t code);
__attribute__((warn_unused_result)) bool kind_takes(const ProtocolCatalog *catalog, const CatalogProperty *property, uint32_t shape,
                                                    const ProtocolText *literal);
__attribute__((warn_unused_result)) uint32_t schema_check(Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog,
                                                          uint32_t type);
void constraint_members(Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog, uint32_t row);
__attribute__((warn_unused_result)) uint32_t graph_check(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t composition_check(Protocol *protocol);
__attribute__((warn_unused_result)) ProtocolPlace graph_component_place(const Protocol *protocol, uint32_t slot);
__attribute__((warn_unused_result)) ProtocolPlace graph_edge_place(const Protocol *protocol, uint32_t slot, uint32_t edge);
void patch_records(Protocol *protocol);
void apply_components(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t commit_data(Protocol *protocol);

__attribute__((warn_unused_result)) bool constant_tree(Protocol *protocol, const uint8_t *program, uint32_t length, ConstantTree *tree);
__attribute__((warn_unused_result)) bool constant_call(Protocol *protocol, ProtocolText program, ConstantTree *tree, RecordsOp *call);
void constant_write(ProtocolWriter *writer, const ConstantTree *tree, uint32_t root);
void defaults_write(ProtocolWriter *writer, const ProtocolCatalog *catalog, const CatalogFunction *entry, const ConstantTree *tree);

__attribute__((warn_unused_result)) bool batch_begin(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) bool batch_wrapper(const Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key);
__attribute__((warn_unused_result)) uint32_t batch_list(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) bool batch_event(Protocol *protocol, const JsonEvent *event);
void batch_after(Protocol *protocol, const JsonEvent *event);
void finish_message(Protocol *protocol);

__attribute__((warn_unused_result)) uint32_t call_id_value(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t commit_call(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t call_defer(Protocol *protocol);
void call_scan(Protocol *protocol, const JsonEvent *event);
void call_answer(Protocol *protocol);
void response_error(ProtocolWriter *writer, uint32_t code, const ProtocolText *message);
__attribute__((warn_unused_result)) bool result_json(Protocol *protocol, const uint8_t *record, bool *valid);

enum { receive_ok = 0, receive_blocked = 1, receive_bad = 2, receive_wait = 3 };

__attribute__((warn_unused_result)) uint32_t agent_receive(Protocol *protocol, const uint8_t *record);
__attribute__((warn_unused_result)) uint32_t calls_find(const Protocol *protocol, const ProtocolText *ident);
__attribute__((warn_unused_result)) uint32_t response_value(Protocol *protocol, const JsonEvent *event);


__attribute__((warn_unused_result)) uint32_t commit_response(Protocol *protocol);
__attribute__((warn_unused_result)) uint32_t outbox_full(Protocol *protocol);

__attribute__((warn_unused_result)) bool page_gone(const Protocol *protocol, uint32_t surface, uint32_t seen);
__attribute__((warn_unused_result)) bool record_late(Protocol *protocol, const uint8_t *record, uint32_t kind);
void press_sent(Protocol *protocol, uint32_t input);
__attribute__((warn_unused_result)) uint32_t press_answered(Protocol *protocol, const JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t press_commit(Protocol *protocol);
void press_tell(Protocol *protocol);
__attribute__((warn_unused_result)) bool press_unsent(Protocol *protocol, uint32_t action);
__attribute__((warn_unused_result)) bool action_json(Protocol *protocol, const uint8_t *record, bool *valid);
__attribute__((warn_unused_result)) bool error_json(Protocol *protocol, const uint8_t *record, bool *valid);
__attribute__((warn_unused_result)) ProtocolWriter json_writer(Protocol *protocol);

#include "protocol/src/inline.h"

#endif

