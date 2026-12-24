#ifndef JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H
#define JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum {
    invariant_picture_cap = 64,
    invariant_instance_cap = 1024,
    invariant_state_count = 4,
    invariant_scope_cap = 8,
    invariant_found_cap = 256,
    invariant_seen_cap = 1024,
    invariant_touch = 1,
    invariant_phone = 2,
    invariant_reach = 4,
    invariant_sparse = 8,
    invariant_look_cap = 1024,
    invariant_plan_cap = 256
};

typedef struct {
    const char *rule;
    uint32_t slot;
    uint32_t item;
    uint32_t detail;
} InvariantFound;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t node;
    uint32_t stamp;
    uint32_t now;
    uint32_t before;
    bool used;
    bool known;
    uint8_t rises[invariant_state_count];
    uint8_t falls[invariant_state_count];
} InvariantInstance;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t opener_row;
    uint32_t opener_item;
    bool focus_inside;
} InvariantScope;

typedef struct {
    uint64_t key;
    uint32_t detail;
} InvariantLook;

typedef struct {
    InvariantLook looks[invariant_look_cap];
    uint32_t look_count;
    uint32_t draws[invariant_plan_cap];
    uint64_t keys[invariant_plan_cap];
    uint32_t planned;
    uint32_t top;
    uint32_t bottom;
} InvariantLooks;

typedef struct {
    InvariantInstance instances[invariant_instance_cap];
    uint32_t instance_count;
    InvariantScope scopes[invariant_scope_cap];
    uint32_t scope_count;
    uint64_t digest;
    uint64_t data;
    uint64_t now;
    uint64_t last_input;
    uint32_t action_sequence;
    uint32_t records;
    uint32_t messages;
    uint32_t presses;
    uint32_t tabs;
    uint32_t moves;
    uint32_t edit_length;
    uint32_t edit_caret;
    bool editing;
    bool started;
    bool animating;
    bool gesture;
    bool gesture_ending;
    bool round_trip;
    bool round_trip_ending;
    bool addressed;
    bool touched;
    bool mouse; // the pointer that acted last: a touch page draws hover under a mouse, as a tablet with a trackpad does
} InvariantTimeline;

typedef struct {
    uint64_t digests[invariant_picture_cap];
    uint64_t drawn[invariant_picture_cap];
    uint32_t taken;
} InvariantPictures;

typedef struct {
    uint32_t options;
    uint32_t frames;
    uint32_t builds;
    bool counting;
    uint32_t jumps;
    uint32_t cause;
    bool focus_moved;
    bool edited;
    uint32_t focus_row;
    uint32_t focus_item;
    InvariantFound found[invariant_found_cap];
    uint32_t found_count;
    InvariantFound seen[invariant_seen_cap];
    uint32_t seen_count;
    InvariantTimeline timeline;
    InvariantLooks looks;
    InvariantPictures pictures;
} Invariants;

typedef struct {
    const uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pixel_bytes;
    uint32_t scale;
    uint32_t first;
    uint32_t rows;
} InvariantRaster;

void invariants_start(Invariants *checks, uint32_t options);
void invariants_note(Invariants *checks, JuiBytes record);
uint32_t invariant_place(const JuiFrame *frame, uint32_t node);
void invariants_before_frame(Invariants *checks, const JuiEngine *engine);
uint32_t invariants_frame(Invariants *checks, JuiEngine *engine);
uint32_t invariants_contrast_plan(Invariants *checks, JuiEngine *engine);
uint32_t invariants_contrast(Invariants *checks, JuiEngine *engine, const InvariantRaster *raster);
uint32_t invariants_contrast_missed(Invariants *checks, JuiEngine *engine);
uint32_t invariants_bar(Invariants *checks, JuiEngine *engine, JuiRect whole, JuiRect seen);
uint32_t invariants_picture(Invariants *checks, JuiEngine *engine, uint64_t digest, uint64_t picture);

#endif
