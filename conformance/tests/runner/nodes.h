#ifndef JUI_CONFORMANCE_TESTS_RUNNER_NODES_H
#define JUI_CONFORMANCE_TESTS_RUNNER_NODES_H

#include "conformance/tests/runner/internal.h"
#include "core/engine/engine.h"
#include "core/engine/walk.h"

enum { nodes_key_cap = 256, nodes_name_bytes = 64, nodes_pointer_bytes = 256 };

typedef struct {
    uint32_t component;
    uint32_t kind;
    uint32_t item;
    uint32_t parent;
    uint64_t props;
    uint32_t metadata;
    uint32_t emitted;
    uint32_t marked;
    bool created;
} NodeShot;

typedef struct {
    NodeShot shots[jui_frame_node_cap];
    uint32_t count;
} NodeFrame;

void nodes_begin(void);
void nodes_typed(uint32_t booleans);
void nodes_increment(bool enabled);
void nodes_end(void);
void nodes_step(void);
void nodes_settle(void);
const NodeFrame *nodes_frame(void);
uint32_t nodes_value(uint32_t node, VText name, uint32_t *value);
uint32_t nodes_data(VText pointer, uint32_t *node);
uint32_t nodes_data_at(uint32_t node, VText pointer, uint32_t *value);
bool nodes_binding(uint32_t node, VText name, VText *path);
uint32_t nodes_model(uint32_t node);
bool nodes_pending(uint32_t node);
VText nodes_pending_ident(uint32_t node);
VText nodes_pointer(uint32_t node);
bool nodes_a11y(uint32_t node, uint32_t *role, uint32_t *flags, VText *label);
bool nodes_occupies(uint32_t node);
JuiEngine *nodes_engine(void);
uint32_t nodes_raw(uint32_t node);
void nodes_tap_reset(void);
void nodes_announce_increment(const RecordsCatalog *catalog);
bool nodes_ensure_viewport(void);
bool nodes_tap(uint32_t node);
void nodes_watch(VText text);
bool nodes_watched_seen(void);
uint32_t nodes_judge_lines(uint32_t errors, uint32_t actions);

#endif
