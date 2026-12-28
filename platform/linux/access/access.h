#ifndef JUI_PLATFORM_LINUX_ACCESS_ACCESS_H
#define JUI_PLATFORM_LINUX_ACCESS_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

enum access_limits { access_node_cap = 640, access_text_bytes = 32768, access_none = 0, access_positions = 5 };

typedef struct {
    uint32_t identity;
    uint32_t parent;
    uint32_t order;
    uint32_t role;
    uint32_t flags;
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    uint32_t text_at;
    uint32_t name_length;
    uint32_t value_length;
    uint16_t description_length;
    bool clipped;
} AccessNode;

typedef struct {
    AccessNode nodes[access_node_cap];
    char text[access_text_bytes];
    uint32_t text_used;
    uint32_t count;
    uint32_t updates;
    uint32_t refused;
    uint32_t clipped;
} AccessTree;

void access_reset(AccessTree *tree);
bool access_apply(AccessTree *tree, const uint8_t *bytes, uint32_t length);
const AccessNode *access_named(const AccessTree *tree, const char *name, bool prefix);
const AccessNode *access_node(const AccessTree *tree, uint32_t identity);
const AccessNode *access_focused(const AccessTree *tree);
bool access_protects(const AccessTree *tree);
const char *access_name(const AccessTree *tree, const AccessNode *node);
uint32_t access_position(const AccessTree *tree, const AccessNode *node, uint32_t word);
const char *access_value(const AccessTree *tree, const AccessNode *node);
const char *access_description(const AccessTree *tree, const AccessNode *node);

#endif
