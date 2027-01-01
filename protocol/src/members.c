#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

typedef struct {
    Protocol *protocol;
    const ProtocolCatalog *catalog;
    const CatalogProperty *owner;
    ProtocolText key;
    AnswerRow wanted;
    const uint8_t *pool;
    const RecordsOp *ops;
    uint32_t item;
} MemberWalk;

static AnswerPlace member_place(const MemberWalk *walk, const ProtocolText *member) {
    return (AnswerPlace){walk->key, walk->item, *member};
}

static ProtocolText pool_text(const MemberWalk *walk, uint32_t entry) {
    ProtocolText text = {walk->pool + walk->ops[entry].offset, walk->ops[entry].length};
    return text;
}

static bool same_text(const ProtocolText *left, const ProtocolText *right) {
    return left->length == right->length && memcmp(left->bytes, right->bytes, left->length) == 0;
}

static void check_value(const MemberWalk *walk, uint32_t row, uint32_t value, const ProtocolText *key) {
    AnswerValue given = {shape_of_op(walk->ops[value].code), pool_text(walk, value)};
    AnswerPlace place = member_place(walk, key);
    (void)answer_value(walk->protocol, &place, &given, &(AnswerRow){walk->catalog, row, NULL, 0});
}

static void check_member(const MemberWalk *walk, const OpMember *member) {
    ProtocolText key = pool_text(walk, member->key);
    const CatalogProperty *owner = walk->owner;
    uint32_t index = catalog_member(walk->catalog, owner->first, owner->count, &key);
    if (index == RECORDS_NONE) {
        if ((owner->flags & catalog_property_closed) != 0) {
            AnswerPlace place = member_place(walk, &key);
            answer_plain(walk->protocol, &place, "unknown; one of ", &(AnswerRows){walk->catalog, owner->first, owner->count, false});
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
            AnswerPlace place = member_place(walk, &name);
            answer_plain(walk->protocol, &place, "missing", NULL);
        }
    }
}

__attribute__((minsize)) static void check_object(const MemberWalk *walk, uint32_t object) {
    static const ProtocolText whole = {NULL, 0};
    uint32_t shape = shape_of_op(walk->ops[object].code);
    if (shape == shape_dynamic || shape == shape_path) {
        return;
    }
    if (shape != shape_object) {
        AnswerValue given = {shape, pool_text(walk, object)};
        AnswerPlace place = member_place(walk, &whole);
        answer_wrong(walk->protocol, &place, &given, &walk->wanted);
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

static void check_root(MemberWalk *walk, uint32_t root) {
    if (walk->owner->kind == catalog_kind_array) {
        check_items(walk, root);
    } else {
        check_object(walk, root);
    }
}

__attribute__((minsize)) void constraint_members(Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog, uint32_t row) {
    const CatalogProperty *owner = &catalog->properties[row];
    if ((owner->flags & catalog_property_members) == 0 || outbox_record_kind(&protocol->outbox, place) != records_kind_property) {
        return;
    }
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    RecordsProperty value;
    memcpy(&value, record, sizeof value);
    const uint8_t *blob = record + value.text.offset;
    if (value.value != records_value_program || !program_load(protocol, blob, value.text.length)) {
        return;
    }
    const RecordsProgramWriter *program = &protocol->program;
    const uint8_t *pool = blob + records_program_header_bytes + program->op_count * records_size_op;
    MemberWalk walk = {protocol, catalog, owner, record_key_text(protocol, place), {catalog, row, NULL, 0}, pool, program->ops, RECORDS_NONE};
    check_root(&walk, program->op_count - 1);
}
