#include <stddef.h>
#include <string.h>

#include "protocol/src/told.h"

typedef struct {
    Protocol *protocol;
    const ProtocolCatalog *catalog;
    const CatalogProperty *owner;
    ProtocolText key;
    ToldRow wanted;
    const uint8_t *pool;
    const RecordsOp *ops;
    uint32_t item;
    MemberFindings *findings;
} MemberWalk;

static ToldPlace member_place(const MemberWalk *walk, const ProtocolText *member) {
    return (ToldPlace){walk->key, walk->item, *member};
}

static void member_note(const MemberWalk *walk, const ProtocolText *member) {
    MemberFindings *findings = walk->findings;
    if (findings->count == 0) {
        findings->item = walk->item;
        findings->member = *member;
    }
    findings->count++;
}

static ProtocolText pool_text(const MemberWalk *walk, uint32_t entry) {
    ProtocolText text = {walk->pool + walk->ops[entry].offset, walk->ops[entry].length};
    return text;
}

static bool same_text(const ProtocolText *left, const ProtocolText *right) {
    return left->length == right->length && memcmp(left->bytes, right->bytes, left->length) == 0;
}

static void check_value(const MemberWalk *walk, uint32_t row, uint32_t value, const ProtocolText *key) {
    ToldValue given = {shape_of_op(walk->ops[value].code), pool_text(walk, value)};
    ToldPlace place = member_place(walk, key);
    ToldRow wanted = {walk->catalog, row};
    if (!kind_takes(walk->catalog, &walk->catalog->properties[row], given.shape, &given.literal)) {
        told_wrong(walk->protocol, &place, &given, &wanted);
        member_note(walk, key);
        return;
    }
    double number = 0.0;
    if (given.shape == shape_number && given.literal.length == sizeof number) {
        memcpy(&number, given.literal.bytes, sizeof number);
        if (told_bound(walk->protocol, &place, number, &wanted)) {
            member_note(walk, key);
        }
    }
}

static void check_member(const MemberWalk *walk, const OpMember *member) {
    ProtocolText key = pool_text(walk, member->key);
    const CatalogProperty *owner = walk->owner;
    uint32_t index = catalog_member(walk->catalog, owner->first, owner->count, &key);
    if (index == RECORDS_NONE) {
        if ((owner->flags & catalog_property_closed) != 0) {
            ToldPlace place = member_place(walk, &key);
            told_unknown(walk->protocol, &place, &(ToldRows){walk->catalog, owner->first, owner->count});
            member_note(walk, &key);
        }
        return;
    }
    check_value(walk, owner->first + index, member->value, &key);
}

static bool object_has(const MemberWalk *walk, uint32_t object, const ProtocolText *name) {
    OpMember member = op_member_last(walk->ops, object);
    for (uint32_t pair = 0; pair < walk->ops[object].count && member.key != RECORDS_NONE; pair++) {
        ProtocolText key = pool_text(walk, member.key);
        if (same_text(&key, name)) {
            return true;
        }
        member = op_member_previous(walk->ops, &member);
    }
    return false;
}

static void check_present(const MemberWalk *walk, uint32_t object) {
    const CatalogProperty *owner = walk->owner;
    for (uint32_t i = 0; i < owner->count; i++) {
        const CatalogProperty *member = &walk->catalog->properties[owner->first + i];
        ProtocolText name = catalog_text(walk->catalog, member->name);
        if ((member->flags & catalog_property_required) != 0 && !object_has(walk, object, &name)) {
            ToldPlace place = member_place(walk, &name);
            told_plain(walk->protocol, &place, "missing");
            member_note(walk, &name);
        }
    }
}

static void check_object(const MemberWalk *walk, uint32_t object) {
    static const ProtocolText whole = {NULL, 0};
    uint32_t shape = shape_of_op(walk->ops[object].code);
    if (shape == shape_dynamic || shape == shape_path) {
        return;
    }
    if (shape != shape_object) {
        ToldValue given = {shape, pool_text(walk, object)};
        ToldPlace place = member_place(walk, &whole);
        told_wrong(walk->protocol, &place, &given, &walk->wanted);
        member_note(walk, &whole);
        return;
    }
    OpMember member = op_member_last(walk->ops, object);
    for (uint32_t pair = 0; pair < walk->ops[object].count && member.key != RECORDS_NONE; pair++) {
        check_member(walk, &member);
        member = op_member_previous(walk->ops, &member);
    }
    check_present(walk, object);
}

static void check_items(MemberWalk *walk, uint32_t list) {
    if (walk->ops[list].code != records_op_list) {
        return;
    }
    uint32_t end = list;
    for (uint32_t item = walk->ops[list].count; item > 0 && end > 0; item--) {
        walk->item = item - 1;
        check_object(walk, end - 1);
        end = op_subtree_start(walk->ops, end - 1);
    }
}

MemberFindings constraint_members(Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog, uint32_t row) {
    MemberFindings findings = {0, RECORDS_NONE, {NULL, 0}};
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    RecordsProperty value;
    memcpy(&value, record, sizeof value);
    const uint8_t *blob = record + value.text.offset;
    if (value.value != records_value_program || !program_load(protocol, blob, value.text.length)) {
        return findings;
    }
    const RecordsProgramWriter *program = &protocol->program;
    const uint8_t *pool = blob + records_program_header_bytes + program->op_count * records_size_op;
    MemberWalk walk = {protocol, catalog, &catalog->properties[row], record_key_text(protocol, place), {catalog, row}, pool, program->ops, RECORDS_NONE, &findings};
    if (walk.owner->kind == catalog_kind_array) {
        check_items(&walk, program->op_count - 1);
    } else {
        check_object(&walk, program->op_count - 1);
    }
    return findings;
}
