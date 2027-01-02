#ifndef JUI_CORE_ENGINE_WALK_H
#define JUI_CORE_ENGINE_WALK_H

#include "core/frame/frame.h"

typedef struct {
    uint32_t component;
    uint32_t catalog;
    uint32_t kind;
    uint32_t parent;
    uint32_t first;
    uint32_t count;
    uint32_t data;
    uint32_t item;
    bool mounted;
} JuiWalkNode;

typedef struct {
    JuiBytes name;
    uint32_t key;
} JuiWalkProperty;

__attribute__((warn_unused_result)) uint32_t jui_walk_count(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_walk_node(const JuiEngine *engine, uint32_t node, JuiWalkNode *out);
__attribute__((warn_unused_result)) bool jui_walk_binding(const JuiEngine *engine, uint32_t node, const JuiWalkProperty *property,
                                                          JuiBytes *path);
__attribute__((warn_unused_result)) bool jui_walk_value(JuiEngine *engine, uint32_t node, const JuiWalkProperty *property, JuiValue *value);

#endif
