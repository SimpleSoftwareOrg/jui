#ifndef JUI_PLATFORM_LINUX_ATSPI_ACCESSIBLE_H
#define JUI_PLATFORM_LINUX_ATSPI_ACCESSIBLE_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/access/access.h"
#include "dbus.h"

enum accessible_limits { accessible_path_bytes = 64, accessible_state_words = 2, accessible_attribute_cap = 5 };

enum accessible_object { accessible_application = 0, accessible_window = 1, accessible_node = 2, accessible_unknown = 3 };

enum accessible_role {
    accessible_role_application = 75,
    accessible_role_frame = 23,
    accessible_role_entry = 79,
    accessible_role_text = 61,
    accessible_role_password_text = 40
};

typedef struct {
    uint32_t kind;
    const AccessNode *node;
} AccessibleObject;

typedef struct {
    const char *name;
    uint32_t value;
} AccessibleAttribute;

AccessibleObject accessible_object(const AccessTree *tree, DbusText path);
void accessible_path(AccessibleObject object, char *path);
void accessible_node_path(uint32_t identity, char *path);
uint32_t accessible_role(AccessibleObject object);
const char *accessible_role_name(AccessibleObject object);
void accessible_states(AccessibleObject object, uint32_t *words);
uint32_t accessible_attributes(const AccessTree *tree, AccessibleObject object, AccessibleAttribute *attributes);
uint32_t accessible_child_count(const AccessTree *tree, AccessibleObject object);
AccessibleObject accessible_child_at(const AccessTree *tree, AccessibleObject object, uint32_t index);
AccessibleObject accessible_parent(const AccessTree *tree, AccessibleObject object);
uint32_t accessible_index(const AccessTree *tree, AccessibleObject object);
AccessibleObject accessible_at_point(const AccessTree *tree, int32_t across, int32_t down);

#endif
