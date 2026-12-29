#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t first;
    uint32_t count;
} AllowedNames;

__attribute__((noinline)) static const ProtocolCatalog *known_catalog(const Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    if (slot >= records_cap_component || graph->member[slot] == 0) {
        return NULL;
    }
    const ProtocolCatalog *catalog = catalog_table(protocol, graph->catalog[slot]);
    return catalog != NULL && graph->type[slot] < catalog->type_count ? catalog : NULL;
}

static ProtocolText type_name(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {NULL, 0};
    const ProtocolCatalog *catalog = known_catalog(protocol, slot);
    if (catalog != NULL) {
        text = catalog_text(catalog, catalog->types[protocol->graph.type[slot]].name);
    }
    return text;
}

static AllowedNames allowed(const Protocol *protocol, uint32_t slot, bool parents) {
    AllowedNames names = {known_catalog(protocol, slot), 0, 0};
    if (names.catalog != NULL) {
        const CatalogType *entry = &names.catalog->types[protocol->graph.type[slot]];
        names.first = parents ? entry->parents : entry->children;
        names.count = parents ? entry->parent_count : entry->child_count;
    }
    return names;
}

static bool listed(const AllowedNames *names, const ProtocolText *name) {
    return catalog_listed(names->catalog, names->first, names->count, name);
}

static bool refuses(const Protocol *protocol, uint32_t slot, const ProtocolText *parent) {
    AllowedNames names = allowed(protocol, slot, true);
    return names.count > 0 && !listed(&names, parent);
}

static uint32_t lowest_under(Protocol *protocol, uint32_t owner, uint32_t lowest) {
    ProtocolGraph *graph = &protocol->graph;
    ProtocolText type = type_name(protocol, owner);
    for (uint32_t i = 0; i < graph->count[owner]; i++) {
        uint32_t slot = graph->targets[graph->first[owner] + i];
        graph->looked_at++;
        lowest = slot < lowest && refuses(protocol, slot, &type) ? slot : lowest;
    }
    return lowest;
}

static uint32_t refused_slot(Protocol *protocol) {
    const ProtocolGraph *graph = &protocol->graph;
    ProtocolText surface = {(const uint8_t *)"Surface", text_size("Surface")};
    uint32_t lowest = protocol->slots.high_water;
    if (graph->root < lowest && refuses(protocol, graph->root, &surface)) {
        lowest = graph->root;
    }
    for (uint32_t owner = 0; owner < protocol->slots.high_water; owner++) {
        lowest = graph->member[owner] != 0 ? lowest_under(protocol, owner, lowest) : lowest;
    }
    return lowest;
}

static uint32_t fail_parent(Protocol *protocol, uint32_t slot) {
    ProtocolPlace place = graph_component_place(protocol, slot);
    return protocol_fail_place(protocol, records_code_unallowed_parent, "Component cannot be placed under this parent", &place);
}

static uint32_t fail_child(Protocol *protocol, uint32_t slot, uint32_t edge) {
    ProtocolPlace place = graph_edge_place(protocol, slot, edge);
    return protocol_fail_place(protocol, records_code_unallowed_child, "Container cannot contain this child", &place);
}

static uint32_t check_children(Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    AllowedNames names = allowed(protocol, slot, false);
    for (uint32_t i = 0; names.count > 0 && i < graph->count[slot]; i++) {
        ProtocolText type = type_name(protocol, graph->targets[graph->first[slot] + i]);
        if (type.length > 0 && !listed(&names, &type)) {
            return fail_child(protocol, slot, i);
        }
    }
    return 0;
}

static bool catalog_declares(const ProtocolCatalog *catalog) {
    for (uint32_t i = 0; i < catalog->type_count; i++) {
        if (catalog->types[i].parent_count > 0 || catalog->types[i].child_count > 0) {
            return true;
        }
    }
    return false;
}

static bool declared(const Protocol *protocol) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    for (uint32_t i = 0; i < catalogs->configured_count; i++) {
        if (catalog_declares(catalogs->configured[i])) {
            return true;
        }
    }
    return false;
}

uint32_t composition_check(Protocol *protocol) {
    uint32_t code = 0;
    bool active = declared(protocol);
    protocol->graph.looked_at = 0;
    uint32_t refused = active ? refused_slot(protocol) : 0;
    for (uint32_t slot = 0; code == 0 && active && slot < protocol->slots.high_water; slot++) {
        if (protocol->graph.member[slot] != 0) {
            code = slot == refused ? fail_parent(protocol, slot) : check_children(protocol, slot);
        }
    }
    return code;
}

static bool gives_room(const Protocol *protocol, uint32_t owner) {
    const ProtocolCatalog *catalog = known_catalog(protocol, owner);
    if (catalog == NULL || (catalog->flags & catalog_package_layout) != 0) {
        return true;
    }
    ProtocolText type = catalog_text(catalog, catalog->types[protocol->graph.type[owner]].name);
    return text_is(&type, "Row") || text_is(&type, "Column");
}

static void look_under(Protocol *protocol, uint32_t owner) {
    static const uint8_t weight[] = {'w', 'e', 'i', 'g', 'h', 't'};
    const ProtocolGraph *graph = &protocol->graph;
    for (uint32_t i = 0; i < graph->count[owner]; i++) {
        uint32_t slot = graph->targets[graph->first[owner] + i];
        ProtocolText name = slot_text(protocol, slot);
        if (protocol->slots.weighted[slot] && !already_told(protocol, hash_text(weight[0], &name))) {
            ProtocolPlace place = graph_component_place(protocol, slot);
            place.key = (ProtocolText){weight, sizeof weight};
            protocol_tell_place(protocol, "\"weight\" counts only directly in a Row or Column", &place);
        }
    }
}

typedef struct {
    ProtocolText ident;
    uint32_t index;
    uint32_t tabs;
    uint32_t children;
} DockFound;

__attribute__((noinline, minsize)) static bool is_dock(const Protocol *protocol, const RecordsComponent *record) {
    const ProtocolCatalog *catalog = catalog_table(protocol, record->catalog);
    if (catalog == NULL || record->type >= catalog->type_count) {
        return false;
    }
    ProtocolText name = catalog_text(catalog, catalog->types[record->type].name);
    return strcmp(catalog->catalog_id, "io.github.simplesoftwareorg.jui.dock.v1") == 0 && text_is(&name, "Dock");
}

static void tell_dock(Protocol *protocol, const ProtocolPlace *place, const ProtocolText *member, const ProtocolWriter *writer) {
    static const ProtocolText dock_type = {(const uint8_t *)"Dock", sizeof "Dock" - 1};
    ProtocolComponent *component = &protocol->message.component;
    if (writer->failed) {
        return;
    }
    protocol->message.answer_used = writer->used;
    component->ident.present = name_set(&component->ident, &place->component);
    component->type.present = name_set(&component->type, &dock_type);
    place_member(protocol, place, member);
    (void)protocol_tell(protocol);
}

static void dock_count_tell(Protocol *protocol, const DockFound *dock, uint32_t tabs, uint32_t kids) {
    static const uint8_t key[] = {'c', 'h', 'i', 'l', 'd', 'r', 'e', 'n'};
    static const ProtocolText empty = {NULL, 0};
    ProtocolWriter writer = {protocol->message.said, protocol_answer_cap, 0, false};
    writer_text(&writer, "\"children\" has ");
    writer_unsigned(&writer, kids, 1);
    writer_text(&writer, ", \"tabs\" has ");
    writer_unsigned(&writer, tabs, 1);
    writer_text(&writer, " (expected ");
    writer_unsigned(&writer, tabs + 1, 1);
    writer_text(&writer, ")");
    ProtocolPlace place = {dock->index, dock->ident, {key, sizeof key}, RECORDS_NONE};
    tell_dock(protocol, &place, &empty, &writer);
}

static void dock_dup_tell(Protocol *protocol, const DockFound *dock, uint32_t item, const ProtocolText *value) {
    static const uint8_t tabs_key[] = {'t', 'a', 'b', 's'};
    static const uint8_t value_key[] = {'v', 'a', 'l', 'u', 'e'};
    ProtocolWriter writer = {protocol->message.said, protocol_answer_cap, 0, false};
    writer_text(&writer, "\"tabs\" has duplicate value \"");
    writer_raw(&writer, value->bytes, value->length);
    writer_text(&writer, "\"");
    ProtocolPlace place = {dock->index, dock->ident, {tabs_key, sizeof tabs_key}, item};
    ProtocolText member = {value_key, sizeof value_key};
    tell_dock(protocol, &place, &member, &writer);
}

__attribute__((minsize)) static ProtocolText tab_value(const RecordsProgramWriter *program, uint32_t object) {
    ProtocolText empty = {NULL, 0};
    if (program->ops[object].code != records_op_object) {
        return empty;
    }
    OpMember member = op_member_last(program->ops, object);
    for (uint32_t pair = 0; pair < program->ops[object].count && member.key != RECORDS_NONE; pair++) {
        ProtocolText key = {program->pool + program->ops[member.key].offset, program->ops[member.key].length};
        bool keyed = program->ops[member.key].code == records_op_string && text_is(&key, "value");
        if (keyed && program->ops[member.value].code == records_op_string) {
            return (ProtocolText){program->pool + program->ops[member.value].offset, program->ops[member.value].length};
        }
        member = op_member_previous(program->ops, &member);
    }
    return empty;
}

static bool same_value(const ProtocolText *left, const ProtocolText *right) {
    return left->bytes != NULL && right->bytes != NULL && left->length == right->length &&
           (left->length == 0 || memcmp(left->bytes, right->bytes, left->length) == 0);
}

static bool value_in_range(const RecordsProgramWriter *program, uint32_t from_end, uint32_t stop_end, const ProtocolText *wanted) {
    uint32_t end = from_end;
    while (end > stop_end) {
        uint32_t object = end - 1;
        ProtocolText value = tab_value(program, object);
        if (same_value(&value, wanted)) {
            return true;
        }
        end = op_subtree_start(program->ops, object);
    }
    return false;
}

static void dock_check_dups(Protocol *protocol, const DockFound *dock, uint32_t list) {
    const RecordsProgramWriter *program = &protocol->program;
    uint32_t end = list;
    for (uint32_t item = program->ops[list].count; item > 0 && end > 0; item--) {
        uint32_t object = end - 1;
        uint32_t prev = op_subtree_start(program->ops, object);
        ProtocolText value = tab_value(program, object);
        if (value.bytes != NULL && value_in_range(program, prev, 0, &value) && !value_in_range(program, list, end, &value)) {
            dock_dup_tell(protocol, dock, item - 1, &value);
        }
        end = prev;
    }
}

static bool dock_load_tabs(Protocol *protocol, uint32_t tabs_place, uint32_t *list) {
    const uint8_t *record = outbox_view(&protocol->outbox) + tabs_place;
    RecordsProperty prop;
    memcpy(&prop, record, sizeof prop);
    if (prop.value != records_value_program || !program_load(protocol, record + prop.text.offset, prop.text.length)) {
        return false;
    }
    *list = protocol->program.op_count - 1;
    return protocol->program.ops[*list].code == records_op_list;
}

static bool dock_children_count(const Protocol *protocol, uint32_t place, uint32_t *count) {
    RecordsChildren record;
    memcpy(&record, outbox_view(&protocol->outbox) + place, sizeof record);
    *count = record.count;
    return record.template == RECORDS_NONE;
}

static void dock_scan(Protocol *protocol, uint32_t start, DockFound *dock) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t cursor = start + outbox_record_length(outbox, start);
    for (; cursor < outbox->used && outbox_record_kind(outbox, cursor) != records_kind_component; cursor += outbox_record_length(outbox, cursor)) {
        uint32_t kind = outbox_record_kind(outbox, cursor);
        ProtocolText key = record_key_text(protocol, cursor);
        if (kind == records_kind_property && text_is(&key, "tabs")) {
            dock->tabs = cursor;
        } else if (kind == records_kind_children && text_is(&key, "children")) {
            dock->children = cursor;
        }
    }
}

static void dock_check_one(Protocol *protocol, uint32_t place, uint32_t index) {
    const uint8_t *bytes = outbox_view(&protocol->outbox) + place;
    RecordsComponent record;
    memcpy(&record, bytes, sizeof record);
    if (!is_dock(protocol, &record)) {
        return;
    }
    DockFound dock = {{bytes + record.component_id.offset, record.component_id.length}, index, RECORDS_NONE, RECORDS_NONE};
    dock_scan(protocol, place, &dock);
    uint32_t list = 0;
    uint32_t kids = 0;
    if (dock.tabs == RECORDS_NONE || !dock_load_tabs(protocol, dock.tabs, &list)) {
        return;
    }
    uint32_t tabs = protocol->program.ops[list].count;
    if (dock.children != RECORDS_NONE && dock_children_count(protocol, dock.children, &kids) && kids != tabs + 1) {
        dock_count_tell(protocol, &dock, tabs, kids);
    }
    dock_check_dups(protocol, &dock, list);
}

static void dock_look(Protocol *protocol) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t index = 0;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        if (outbox_record_kind(outbox, place) == records_kind_component) {
            dock_check_one(protocol, place, index);
            index++;
        }
    }
}

void weights_look(Protocol *protocol) {
    uint32_t slots = protocol->message.components != 0 ? protocol->slots.high_water : 0;
    for (uint32_t owner = 0; owner < slots; owner++) {
        if (protocol->graph.member[owner] != 0 && !gives_room(protocol, owner)) {
            look_under(protocol, owner);
        }
    }
    if (protocol->message.components != 0) {
        dock_look(protocol);
    }
}
