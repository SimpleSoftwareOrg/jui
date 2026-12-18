#ifndef JUI_CORE_ENGINE_SRC_PARTS_H
#define JUI_CORE_ENGINE_SRC_PARTS_H

#include "core/engine/engine.h"

void parts_constrain(const JuiEngine *engine, uint32_t node, SdkSize max);
SdkSize parts_measure(const JuiEngine *engine, uint32_t node, SdkSize max);
bool parts_paint(const JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size);
uint32_t parts_event(const JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument);
uint32_t parts_min(uint32_t first, uint32_t second);

typedef struct {
    uint32_t kind;
    JuiBytes key;
    uint32_t value;
    double number;
    JuiBytes text;
} PropertyInput;

uint32_t parts_catalog_named(JuiBytes name);
JuiApplyStatus catalogs_announce(JuiEngine *engine, const RecordsCatalog *record);
void catalogs_reset(JuiEngine *engine);
uint32_t parts_kind_named(JuiBytes name);
uint32_t parts_slot_named(uint32_t kind, JuiBytes key);
JuiBytes parts_property_program(JuiEngine *engine, const PropertyInput *input);
JuiApplyStatus convert_input(JuiEngine *engine, const void *view, uint32_t kind);
uint32_t parts_enum_value(uint32_t kind, JuiBytes key, JuiBytes text);
void build_frame(JuiEngine *engine);
void passes_run(JuiEngine *engine);
void window_report(JuiEngine *engine);
void window_reset(JuiEngine *engine);
void input_pointer(JuiEngine *engine, uint32_t phase, SdkPoint point, uint32_t amount);
void input_key(JuiEngine *engine, uint32_t key);
void input_text(JuiEngine *engine, uint32_t code_point);

#endif
