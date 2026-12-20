#ifndef JUI_RECORDS_RECORDS_H
#define JUI_RECORDS_RECORDS_H

#include <stdbool.h>
#include <stdint.h>

#define RECORDS_NONE UINT32_MAX
#define RECORDS_NO_CATALOG UINT16_MAX

typedef struct {
    uint32_t length;
    uint32_t kind;
    uint32_t sequence;
    uint32_t cause;
} RecordsHeader;

typedef struct {
    uint32_t offset;
    uint32_t length;
} RecordsSpan;

typedef struct {
    uint32_t code;
    uint32_t count;
    uint32_t index;
    uint32_t offset;
    uint32_t length;
} RecordsOp;

typedef struct {
    uint32_t op_count;
    uint32_t pool_bytes;
} RecordsProgram;

enum {
    records_format = 0,
    records_header_bytes = 16,
    records_align = 8,
    records_cap_surface = 16,
    records_cap_catalog = 16,
    records_cap_component = 4096,
    records_cap_type = 256,
    records_cap_key = 256,
    records_cap_function = 256,
    records_cap_pointer = 16,
    records_cap_record_bytes = 65536,
    records_cap_program_ops = 256,
    records_cap_program_stack = 32,
    records_cap_field = 8,
    records_cap_named_key = 256,
    records_role_protocol = 1,
    records_role_render = 2,
    records_role_platform = 3,
    records_role_server = 4,
    records_value_null = 0,
    records_value_boolean = 1,
    records_value_number = 2,
    records_value_string = 3,
    records_value_object = 4,
    records_value_array = 5,
    records_value_program = 6,
    records_surface_send_data_model = 1,
    records_property_action = 1,
    records_property_event = 2,
    records_pointer_down = 1,
    records_pointer_up = 2,
    records_pointer_move = 3,
    records_pointer_cancel = 4,
    records_pointer_scroll = 5,
    records_key_down = 1,
    records_key_up = 2,
    records_key_named_base = 1114112,
    records_modifier_shift = 1,
    records_modifier_control = 2,
    records_modifier_alt = 4,
    records_modifier_meta = 8,
    records_text_commit = 1,
    records_text_preedit = 2,
    records_text_delete_surrounding = 3,
    records_text_selection = 4,
    records_text_compose_region = 5,
    records_scheme_light = 0,
    records_scheme_dark = 1,
    records_contrast_normal = 0,
    records_contrast_high = 1,
    records_motion_full = 0,
    records_motion_reduced = 1,
    records_scroll_android = 0,
    records_scroll_ios = 1,
    records_scroll_desktop = 2,
    records_device_other = 0,
    records_device_phone = 1,
    records_a11y_focus = 1,
    records_a11y_activate = 2,
    records_a11y_set_value = 3,
    records_a11y_increment = 4,
    records_a11y_decrement = 5,
    records_a11y_dismiss = 6,
    records_a11y_scroll_forward = 7,
    records_a11y_scroll_backward = 8,
    records_a11y_long_press = 9,
    records_named_enter = 0,
    records_named_backspace = 1,
    records_named_delete = 2,
    records_named_tab = 3,
    records_named_escape = 4,
    records_named_arrow_left = 5,
    records_named_arrow_right = 6,
    records_named_arrow_up = 7,
    records_named_arrow_down = 8,
    records_named_home = 9,
    records_named_end = 10,
    records_named_page_up = 11,
    records_named_page_down = 12,
    records_named_insert = 13,
    records_named_caps_lock = 14,
    records_named_shift = 15,
    records_named_control = 16,
    records_named_alt = 17,
    records_named_meta = 18,
    records_named_context_menu = 19,
    records_named_f1 = 20,
    records_named_f2 = 21,
    records_named_f3 = 22,
    records_named_f4 = 23,
    records_named_f5 = 24,
    records_named_f6 = 25,
    records_named_f7 = 26,
    records_named_f8 = 27,
    records_named_f9 = 28,
    records_named_f10 = 29,
    records_named_f11 = 30,
    records_named_f12 = 31,
    records_accessibility_label = 248,
    records_accessibility_description = 249,
    records_accessibility_live = 250,
    records_accessibility_hidden = 251,
    records_live_off = 0,
    records_live_polite = 1,
    records_live_assertive = 2,
    records_agent_activated = 1,
    records_code_validation_failed = 1,
    records_code_unallowed_parent = 2,
    records_code_unallowed_child = 3,
    records_code_integrity_error = 4,
    records_code_catalog_not_found = 5,
    records_code_catalog_error = 6,
    records_code_expression_error = 7,
    records_code_execution_error = 8,
    records_code_invalid_function_call = 9,
    records_code_unknown_function = 10,
    records_code_recursion_limit_exceeded = 11,
    records_code_data_error = 12,
    records_code_invalid_action = 13,
    records_code_invalid_reserved_key = 14,
    records_code_unknown_component_type = 15,
    records_code_cyclic_reference = 16,
    records_code_count = 17,
    records_op_null = 1,
    records_op_true = 2,
    records_op_false = 3,
    records_op_number = 4,
    records_op_string = 5,
    records_op_list = 6,
    records_op_object = 7,
    records_op_path = 8,
    records_op_call = 9,
    records_op_index = 10,
    records_op_component = 11,
    records_op_concat = 12,
    records_op_count = 13,
    records_kind_hello = 1,
    records_kind_commit = 2,
    records_kind_catalog = 3,
    records_kind_surface_create = 4,
    records_kind_surface_delete = 5,
    records_kind_component = 6,
    records_kind_property = 7,
    records_kind_children = 8,
    records_kind_data_write = 9,
    records_kind_data_delete = 10,
    records_kind_action = 11,
    records_kind_error = 12,
    records_kind_pointer = 13,
    records_kind_key = 14,
    records_kind_text = 15,
    records_kind_viewport = 16,
    records_kind_frame = 17,
    records_kind_preferences = 18,
    records_kind_a11y_action = 19,
    records_kind_function_call = 20,
    records_kind_function_result = 21,
    records_kind_surface_metadata = 22,
    records_kind_agent_call = 23,
    records_kind_route = 24,
    records_kind_count = 25
};

typedef struct {
    RecordsHeader header;
    uint64_t layout_hash;
    uint32_t version;
    uint32_t role;
} RecordsHello;

typedef struct {
    RecordsHeader header;
    uint32_t message;
    uint32_t flags;
} RecordsCommit;

typedef struct {
    RecordsHeader header;
    uint32_t catalog;
    uint32_t type_count;
    uint64_t catalog_hash;
    RecordsSpan catalog_id;
    RecordsSpan size_hints;
    RecordsSpan functions;
} RecordsCatalog;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t catalog;
    uint32_t flags;
    uint32_t reserved;
    RecordsSpan surface_id;
    RecordsSpan catalog_id;
} RecordsSurfaceCreate;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t reserved;
} RecordsSurfaceDelete;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t catalog;
    uint32_t type;
    uint32_t property_count;
    uint32_t flags;
    RecordsSpan component_id;
    RecordsSpan type_name;
} RecordsComponent;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t key;
    uint32_t value;
    uint32_t flags;
    uint32_t reserved;
    double number;
    RecordsSpan key_name;
    RecordsSpan text;
} RecordsProperty;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t key;
    uint32_t template;
    uint32_t count;
    uint32_t flags;
    RecordsSpan key_name;
    RecordsSpan list;
    RecordsSpan path;
} RecordsChildren;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t value;
    uint32_t flags;
    uint32_t reserved;
    double number;
    RecordsSpan path;
    RecordsSpan text;
} RecordsDataWrite;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t flags;
    RecordsSpan path;
} RecordsDataDelete;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t input;
    uint32_t flags;
    uint64_t time;
    RecordsSpan payload;
    uint64_t digest;
} RecordsAction;

typedef struct {
    RecordsHeader header;
    uint32_t code;
    uint32_t surface;
    uint32_t component;
    uint32_t reserved;
    RecordsSpan path;
    RecordsSpan message;
} RecordsError;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t phase;
    uint32_t pointer;
    int32_t pos_x;
    int32_t pos_y;
    int32_t delta_x;
    int32_t delta_y;
    uint32_t buttons;
    uint32_t modifiers;
} RecordsPointer;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t phase;
    uint32_t code;
    uint32_t modifiers;
    uint32_t flags;
} RecordsKey;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t phase;
    uint32_t cursor_start;
    uint32_t cursor_end;
    uint32_t reserved;
    RecordsSpan text;
} RecordsText;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t width;
    uint32_t height;
    uint32_t scale;
    uint32_t device;
} RecordsViewport;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint64_t wall;
    uint32_t frame;
    uint32_t reserved;
} RecordsFrame;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t scheme;
    uint32_t contrast;
    uint32_t motion;
    uint32_t text_scale;
    uint32_t scroll;
    uint32_t padding;
} RecordsPreferences;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    uint32_t node;
    uint32_t action;
    uint32_t argument;
    uint32_t reserved;
} RecordsA11yAction;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t reserved;
    RecordsSpan call_id;
    RecordsSpan program;
} RecordsFunctionCall;

typedef struct {
    RecordsHeader header;
    uint32_t code;
    uint32_t reserved;
    RecordsSpan call_id;
    RecordsSpan value;
    RecordsSpan message;
} RecordsFunctionResult;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t reserved;
    RecordsSpan metadata;
} RecordsSurfaceMetadata;

typedef struct {
    RecordsHeader header;
    uint32_t surface;
    uint32_t flags;
    RecordsSpan call_id;
    RecordsSpan program;
} RecordsAgentCall;

typedef struct {
    RecordsHeader header;
    uint64_t time;
    RecordsSpan route;
} RecordsRoute;

enum {
    records_pops_fixed = 0,
    records_pops_count = 1,
    records_pops_pairs = 2,
    records_operand_none = 0,
    records_operand_text = 1,
    records_operand_number = 2,
    records_operand_component = 3,
    records_operand_function = 4,
    records_size_span = 8,
    records_size_word = 4,
    records_size_number = 8,
    records_size_op = 20,
    records_program_header_bytes = 8,
    records_program_pool_bytes = 16384
};

typedef struct {
    uint16_t size;
    uint8_t direction;
    uint8_t span_count;
    uint8_t index_count;
    uint8_t optional;
    uint16_t spans[records_cap_field];
    uint16_t indexes[records_cap_field];
    uint32_t caps[records_cap_field];
} RecordsLayout;

typedef struct {
    uint8_t pops_kind;
    uint8_t pops;
    uint8_t pushes;
    uint8_t operand;
} RecordsOpShape;

typedef struct {
    uint8_t *buffer;
    uint32_t capacity;
    uint32_t used;
    uint32_t start;
    uint32_t sequence;
    bool open;
    bool failed;
} RecordsWriter;

typedef struct {
    RecordsOp ops[records_cap_program_ops];
    uint8_t pool[records_program_pool_bytes];
    uint32_t op_count;
    uint32_t pool_used;
    bool failed;
} RecordsProgramWriter;

extern const uint64_t records_layout_hash;
extern const RecordsLayout records_layouts[records_kind_count];
extern const RecordsOpShape records_op_shapes[records_op_count];
extern const char *const records_code_names[records_code_count];

uint32_t records_check(const uint8_t *bytes, uint32_t available);
bool records_hello_matches(const RecordsHello *hello);
const uint8_t *records_span_bytes(const RecordsHeader *header, RecordsSpan span);
bool records_child(const RecordsChildren *children, uint32_t position, uint32_t *component);

bool records_program_check(const uint8_t *program, uint32_t length, bool constant_only);
bool records_program_op(const uint8_t *program, uint32_t length, uint32_t position, RecordsOp *instruction);

void records_writer_open(RecordsWriter *writer, uint8_t *buffer, uint32_t capacity, uint32_t first_sequence);
void *records_writer_start(RecordsWriter *writer, uint32_t kind, uint32_t cause);
RecordsSpan records_writer_tail(RecordsWriter *writer, const void *bytes, uint32_t length);
uint32_t records_writer_finish(RecordsWriter *writer);

void records_program_reset(RecordsProgramWriter *writer);
void records_program_emit(RecordsProgramWriter *writer, uint32_t code, uint32_t count, uint32_t index);
void records_program_text(RecordsProgramWriter *writer, uint32_t code, const uint8_t *text, uint32_t length);
void records_program_number(RecordsProgramWriter *writer, double value);
void records_program_resolve(RecordsProgramWriter *writer, uint32_t catalog, uint32_t function);
uint32_t records_program_finish(const RecordsProgramWriter *writer, uint8_t *out, uint32_t capacity);

#endif
