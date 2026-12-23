#include "accessible.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/sdk/sdk.h"

enum atspi_state {
    state_active = 1,
    state_busy = 3,
    state_checked = 4,
    state_collapsed = 5,
    state_editable = 7,
    state_enabled = 8,
    state_expandable = 9,
    state_expanded = 10,
    state_focusable = 11,
    state_focused = 12,
    state_multi_line = 17,
    state_selectable = 22,
    state_selected = 23,
    state_sensitive = 24,
    state_showing = 25,
    state_single_line = 26,
    state_visible = 30,
    state_indeterminate = 32,
    state_required = 33,
    state_invalid = 36,
    state_checkable = 41,
    state_read_only = 43,
    state_bits = 32
};

static const char path_prefix[] = "/org/a11y/atspi/accessible/";

static const struct {
    uint32_t role;
    const char *name;
} roles[] = {
    {39, "panel"},           {29, "label"},       {43, "push button"},   {39, "panel"},        {27, "image"},
    {7, "check box"},        {79, "entry"},       {31, "list"},          {32, "list item"},    {50, "separator"},
    {54, "status bar"},      {2, "alert"},        {16, "dialog"},        {38, "page tab list"}, {37, "page tab"},
    {39, "panel"},           {33, "menu"},        {35, "menu item"},     {110, "landmark"},    {83, "heading"},
    {88, "link"},            {44, "radio button"}, {130, "switch"},      {51, "slider"},       {42, "progress bar"},
    {64, "tool tip"},        {12, "date editor"}, {55, "table"},         {90, "table row"},    {56, "table cell"},
    {57, "table column header"}, {11, "combo box"}, {98, "list box"},    {32, "list item"},    {65, "tree"},
    {91, "tree item"},       {99, "grouping"},    {111, "log"},
};

static const struct {
    uint32_t flag;
    uint32_t state;
} direct_states[] = {
    {sdk_a11y_busy, state_busy},           {sdk_a11y_checked, state_checked},       {sdk_a11y_expanded, state_expanded},
    {sdk_a11y_has_expanded, state_expandable}, {sdk_a11y_focusable, state_focusable}, {sdk_a11y_focused, state_focused},
    {sdk_a11y_has_selected, state_selectable}, {sdk_a11y_selected, state_selected},   {sdk_a11y_mixed, state_indeterminate},
    {sdk_a11y_required, state_required},   {sdk_a11y_invalid, state_invalid},       {sdk_a11y_has_checked, state_checkable},
    {sdk_a11y_read_only, state_read_only}, {sdk_a11y_multiline, state_multi_line},     {sdk_a11y_active, state_active},
};

AccessibleObject accessible_object(const AccessTree *tree, DbusText path) {
    AccessibleObject object = {accessible_unknown, NULL};
    size_t prefix = sizeof path_prefix - 1;
    if (path.length <= prefix || memcmp(path.text, path_prefix, prefix) != 0) {
        return object;
    }
    DbusText rest = {path.text + prefix, path.length - (uint32_t)prefix};
    object.kind = dbus_equal(rest, "root") ? accessible_application : dbus_equal(rest, "window") ? accessible_window : accessible_unknown;
    char *end = NULL;
    unsigned long identity = object.kind == accessible_unknown ? strtoul(rest.text, &end, 10) : 0;
    object.node = end == rest.text + rest.length ? access_node(tree, (uint32_t)identity) : NULL;
    object.kind = object.node != NULL ? accessible_node : object.kind;
    return object;
}

void accessible_node_path(uint32_t identity, char *path) {
    snprintf(path, accessible_path_bytes, "%s%u", path_prefix, identity);
}

void accessible_path(AccessibleObject object, char *path) {
    if (object.kind == accessible_node) {
        snprintf(path, accessible_path_bytes, "%s%u", path_prefix, object.node->identity);
    } else {
        snprintf(path, accessible_path_bytes, "%s%s", path_prefix, object.kind == accessible_window ? "window" : "root");
    }
}

uint32_t accessible_role(AccessibleObject object) {
    if (object.kind != accessible_node) {
        return object.kind == accessible_window ? accessible_role_frame : accessible_role_application;
    }
    uint32_t role = object.node->role < sizeof roles / sizeof roles[0] ? roles[object.node->role].role : roles[0].role;
    if (role == accessible_role_entry && (object.node->flags & sdk_a11y_protected) != 0) {
        return accessible_role_password_text;
    }
    return role == accessible_role_entry && (object.node->flags & sdk_a11y_multiline) != 0 ? accessible_role_text : role;
}

const char *accessible_role_name(AccessibleObject object) {
    if (object.kind != accessible_node) {
        return object.kind == accessible_window ? "frame" : "application";
    }
    uint32_t role = object.node->role < sizeof roles / sizeof roles[0] ? object.node->role : 0;
    uint32_t shown = accessible_role(object);
    if (shown == accessible_role_password_text) {
        return "password text";
    }
    return shown == accessible_role_text ? "text" : roles[role].name;
}

static void set_state(uint32_t *words, uint32_t state, bool wanted) {
    words[state / state_bits] |= wanted ? 1u << (state % state_bits) : 0u;
}

void accessible_states(AccessibleObject object, uint32_t *words) {
    words[0] = 0;
    words[1] = 0;
    uint32_t flags = object.kind == accessible_node ? object.node->flags : 0u;
    for (size_t index = 0; index < sizeof direct_states / sizeof direct_states[0]; index++) {
        set_state(words, direct_states[index].state, (flags & direct_states[index].flag) != 0);
    }
    bool enabled = (flags & sdk_a11y_disabled) == 0;
    bool shown = (flags & sdk_a11y_hidden) == 0;
    bool editable = object.kind == accessible_node && object.node->role == sdk_role_textbox && !object.node->clipped &&
                    (flags & (sdk_a11y_read_only | sdk_a11y_disabled)) == 0;
    set_state(words, state_enabled, enabled);
    set_state(words, state_sensitive, enabled);
    set_state(words, state_showing, shown);
    set_state(words, state_visible, shown);
    set_state(words, state_collapsed, (flags & sdk_a11y_has_expanded) != 0 && (flags & sdk_a11y_expanded) == 0);
    set_state(words, state_editable, editable);
    set_state(words, state_single_line, editable && (flags & sdk_a11y_multiline) == 0);
    set_state(words, state_active, object.kind == accessible_window);
}

static bool belongs(const AccessTree *tree, const AccessNode *node, AccessibleObject parent) {
    if ((node->flags & sdk_a11y_hidden) != 0) {
        return false;
    }
    if (parent.kind == accessible_node) {
        return node->parent == parent.node->identity;
    }
    return parent.kind == accessible_window && access_node(tree, node->parent) == NULL;
}

static bool before(const AccessNode *first, const AccessNode *second) {
    return first->order < second->order || (first->order == second->order && first->identity < second->identity);
}

static const AccessNode *next_child(const AccessTree *tree, AccessibleObject parent, const AccessNode *previous) {
    const AccessNode *best = NULL;
    for (uint32_t index = 0; index < tree->count; index++) {
        const AccessNode *node = &tree->nodes[index];
        bool later = previous == NULL || before(previous, node);
        best = belongs(tree, node, parent) && later && (best == NULL || before(node, best)) ? node : best;
    }
    return best;
}

uint32_t accessible_child_count(const AccessTree *tree, AccessibleObject object) {
    if (object.kind == accessible_application) {
        return 1;
    }
    uint32_t count = 0;
    for (uint32_t index = 0; index < tree->count; index++) {
        count += belongs(tree, &tree->nodes[index], object) ? 1u : 0u;
    }
    return count;
}

AccessibleObject accessible_child_at(const AccessTree *tree, AccessibleObject object, uint32_t index) {
    if (object.kind == accessible_application) {
        return (AccessibleObject){index == 0 ? accessible_window : accessible_unknown, NULL};
    }
    const AccessNode *child = next_child(tree, object, NULL);
    for (uint32_t step = 0; step < index && child != NULL; step++) {
        child = next_child(tree, object, child);
    }
    return (AccessibleObject){child != NULL ? accessible_node : accessible_unknown, child};
}

AccessibleObject accessible_parent(const AccessTree *tree, AccessibleObject object) {
    if (object.kind != accessible_node) {
        return (AccessibleObject){object.kind == accessible_window ? accessible_application : accessible_unknown, NULL};
    }
    const AccessNode *parent = access_node(tree, object.node->parent);
    return (AccessibleObject){parent != NULL ? accessible_node : accessible_window, parent};
}

uint32_t accessible_index(const AccessTree *tree, AccessibleObject object) {
    if (object.kind != accessible_node) {
        return 0;
    }
    AccessibleObject parent = accessible_parent(tree, object);
    uint32_t index = 0;
    for (uint32_t slot = 0; slot < tree->count; slot++) {
        const AccessNode *node = &tree->nodes[slot];
        index += belongs(tree, node, parent) && before(node, object.node) ? 1u : 0u;
    }
    return index;
}

static bool contains(const AccessNode *node, int32_t across, int32_t down) {
    bool inside = across >= node->left && down >= node->top && across - node->left < node->width && down - node->top < node->height;
    return inside && (node->flags & sdk_a11y_hidden) == 0;
}

AccessibleObject accessible_at_point(const AccessTree *tree, int32_t across, int32_t down) {
    const AccessNode *best = NULL;
    for (uint32_t index = 0; index < tree->count; index++) {
        const AccessNode *node = &tree->nodes[index];
        bool smaller = best == NULL || (int64_t)node->width * node->height < (int64_t)best->width * best->height;
        best = contains(node, across, down) && smaller ? node : best;
    }
    return (AccessibleObject){best != NULL ? accessible_node : accessible_window, best};
}

static bool table_part(uint32_t role) {
    return role == sdk_role_row || role == sdk_role_cell || role == sdk_role_columnheader;
}

static uint32_t add_attribute(AccessibleAttribute *attributes, uint32_t count, const char *name, uint32_t value) {
    if (value == 0) {
        return count;
    }
    attributes[count] = (AccessibleAttribute){name, value};
    return count + 1;
}

uint32_t accessible_attributes(const AccessTree *tree, AccessibleObject object, AccessibleAttribute *attributes) {
    if (object.kind != accessible_node || (object.node->flags & sdk_a11y_positioned) == 0) {
        return 0;
    }
    uint32_t position[access_positions];
    for (uint32_t word = 0; word < access_positions; word++) {
        position[word] = access_position(tree, object.node, word);
    }
    bool table = table_part(object.node->role);
    uint32_t count = add_attribute(attributes, 0, table ? "rowindex" : "posinset", position[0]);
    count = add_attribute(attributes, count, table ? "rowcount" : "setsize", position[1]);
    if (table) {
        count = add_attribute(attributes, count, "colindex", position[2]);
        count = add_attribute(attributes, count, "colcount", position[3]);
    }
    return add_attribute(attributes, count, "level", position[4]);
}
