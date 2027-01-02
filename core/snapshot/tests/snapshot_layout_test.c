#include <stddef.h>
#include <string.h>

#include "core/snapshot/src/internal.h"
#include "ctest/ctest.h"

enum { test_name_bytes = 24 };

static const uint64_t hash_prime = 1000003;

#define FIELD_REF(type, member) (((type *)0)->member)
#define FIELD_ALIGN(type, member) _Alignof(__typeof__(FIELD_REF(type, member)))
#define FIELD_OFFSET(type, member) offsetof(type, member)
#define FIELD_SIZE(type, member) sizeof(FIELD_REF(type, member))
#define STATE_ENTRY(member) 0, #member, FIELD_OFFSET(JuiSnapshotState, member), FIELD_SIZE(JuiSnapshotState, member), FIELD_ALIGN(JuiSnapshotState, member)
#define ENTRY(type, member) #type, #member, FIELD_OFFSET(type, member), FIELD_SIZE(type, member), FIELD_ALIGN(type, member)

typedef struct {
    const char *owner;
    const char *name;
    uint32_t offset;
    uint32_t size;
    uint32_t alignment;
} LayoutField;

typedef struct {
    const char *name;
    uint32_t tag;
    uint32_t size;
    uint32_t alignment;
} LayoutRecord;

typedef struct {
    const char *name;
    uint32_t size;
} LayoutItem;

static LayoutField state_members[] = {
    {STATE_ENTRY(layout_hash)}, {STATE_ENTRY(records)},
    {STATE_ENTRY(sequence)}, {STATE_ENTRY(surface)},
    {STATE_ENTRY(focus)}, {STATE_ENTRY(input_cause)},
    {STATE_ENTRY(answered)},
    {STATE_ENTRY(outbox_sequence)}, {STATE_ENTRY(windows_asked)},
    {STATE_ENTRY(rows)}, {STATE_ENTRY(local_bytes)},
    {STATE_ENTRY(item_state_count)}, {STATE_ENTRY(item_state_dropped)},
    {STATE_ENTRY(said)}, {STATE_ENTRY(say_next)},
    {STATE_ENTRY(notice_flags)}, {STATE_ENTRY(told_bytes)},
    {STATE_ENTRY(windows)}, {STATE_ENTRY(scope_count)},
    {STATE_ENTRY(gutter_count)}, {STATE_ENTRY(gutters)},
    {STATE_ENTRY(drag)}, {STATE_ENTRY(clock)},
    {STATE_ENTRY(packages)}, {STATE_ENTRY(press)},
    {STATE_ENTRY(acted)}, {STATE_ENTRY(meant)},
    {STATE_ENTRY(history)}, {STATE_ENTRY(theme)},
    {STATE_ENTRY(move_count)}, {STATE_ENTRY(open_count)},
    {STATE_ENTRY(kept_lengths)}, {STATE_ENTRY(await_count)},
};

static LayoutItem layout_items[] = {
    {"state", sizeof(JuiSnapshotState)},
    {"move", sizeof(JuiMotionKept)},
    {"open overlay", sizeof(JuiOpenOverlay)},
    {"press effect", sizeof(JuiPressEffect)},
    {"scope", sizeof(JuiScope)},
    {"item state", sizeof(JuiSnapshotItemState)},
    {"item head", sizeof(JuiItemState)},
    {"anchor", sizeof(JuiAnchor)},
    {"row", sizeof(JuiSnapshotRow)},
    {"change", sizeof(JuiChange)},
    {"typed", sizeof(JuiTyped)},
    {"local text", sizeof(SnapshotLocal)},
    {"await", sizeof(JuiAwait)},
    {"told", sizeof(JuiTold)},
    {"kept word of an item", sizeof(uint32_t)},
    {"route entry", sizeof(SnapshotRoute)},
    {"route book", sizeof(SnapshotRoutes)},
    {"route error", sizeof(JuiRouteError)},
};

static LayoutField layout_fields[] = {
    {ENTRY(JuiSnapshotWindow, slot)},
    {ENTRY(JuiSnapshotWindow, item)},
    {ENTRY(JuiSnapshotWindow, first)},
    {ENTRY(JuiSnapshotWindow, count)},
    {ENTRY(JuiSnapshotHistory, count)},
    {ENTRY(JuiSnapshotHistory, done)},
    {ENTRY(JuiSnapshotHistory, used)},
    {ENTRY(JuiSnapshotHistory, surface)},
    {ENTRY(JuiSnapshotHistory, caret)},
    {ENTRY(JuiSnapshotHistory, kind)},
    {ENTRY(JuiSnapshotHistory, hint)},
    {ENTRY(JuiSnapshotHistory, hint_caret)},
    {ENTRY(JuiSnapshotHistory, typed)},
    {ENTRY(JuiSnapshotTheme, theme)},
    {ENTRY(JuiSnapshotTheme, mode)},
    {ENTRY(JuiSnapshotTheme, density)},
    {ENTRY(JuiSnapshotTheme, high_contrast)},
    {ENTRY(JuiSnapshotTheme, reduced_motion)},
    {ENTRY(JuiSnapshotTheme, phone)},
    {ENTRY(JuiSnapshotTheme, text_scale_percent)},
    {ENTRY(JuiSnapshotRow, slot)},
    {ENTRY(JuiSnapshotRow, state)},
    {ENTRY(JuiSnapshotItemState, slot)},
    {ENTRY(JuiSnapshotItemState, item)},
    {ENTRY(JuiSnapshotItemState, value)},
    {ENTRY(JuiSnapshotItemState, anchor)},
    {ENTRY(JuiItemState, row)},
    {ENTRY(JuiItemState, item)},
    {ENTRY(JuiItemState, value)},
    {ENTRY(JuiAnchor, index)},
    {ENTRY(JuiAnchor, key)},
    {ENTRY(JuiAnchor, place)},
    {ENTRY(JuiAnchor, mean)},
    {ENTRY(JuiPlace, row)},
    {ENTRY(JuiPlace, item)},
    {ENTRY(JuiShift, across)},
    {ENTRY(JuiShift, down)},
    {ENTRY(JuiPan, armed)},
    {ENTRY(JuiPan, active)},
    {ENTRY(JuiPan, start)},
    {ENTRY(JuiPan, used)},
    {ENTRY(JuiGutter, row)},
    {ENTRY(JuiGutter, item)},
    {ENTRY(JuiGutter, box)},
    {ENTRY(JuiGutter, height)},
    {ENTRY(JuiFocus, row)},
    {ENTRY(JuiFocus, item)},
    {ENTRY(JuiFocus, within_row)},
    {ENTRY(JuiFocus, within_item)},
    {ENTRY(JuiFocus, list)},
    {ENTRY(JuiFocus, index)},
    {ENTRY(JuiFocus, caret)},
    {ENTRY(JuiFocus, anchor)},
    {ENTRY(JuiFocus, hover_row)},
    {ENTRY(JuiFocus, hover_item)},
    {ENTRY(JuiFocus, hover_at)},
    {ENTRY(JuiFocus, keyboard)},
    {ENTRY(JuiFocus, finger)},
    {ENTRY(JuiFocus, muted)},
    {ENTRY(JuiFocus, was_shown)},
    {ENTRY(JuiFocus, slot)},
    {ENTRY(JuiFocus, compose_start)},
    {ENTRY(JuiFocus, compose_end)},
    {ENTRY(JuiFocus, compose_over)},
    {ENTRY(JuiFocus, cut_row)},
    {ENTRY(JuiFocus, cut_item)},
    {ENTRY(JuiFocus, cut_text)},
    {ENTRY(JuiFocus, clicks)},
    {ENTRY(JuiFocus, click_time)},
    {ENTRY(JuiFocus, click_point)},
    {ENTRY(JuiFocus, click_row)},
    {ENTRY(JuiFocus, selecting)},
    {ENTRY(JuiFocus, select_all)},
    {ENTRY(JuiFocus, caret_reveal)},
    {ENTRY(JuiFocus, by_tab)},
    {ENTRY(JuiFocus, tab_pending)},
    {ENTRY(JuiFocus, caret_column)},
    {ENTRY(JuiFocus, order)},
    {ENTRY(JuiDrag, place)},
    {ENTRY(JuiDrag, axis)},
    {ENTRY(JuiDrag, start)},
    {ENTRY(JuiDrag, start_offset)},
    {ENTRY(JuiDrag, last)},
    {ENTRY(JuiDrag, last_raw)}, {ENTRY(JuiDrag, raw)}, {ENTRY(JuiDrag, fine)},
    {ENTRY(JuiDrag, velocity)},
    {ENTRY(JuiDrag, motion_clock)},
    {ENTRY(JuiDrag, fling_duration)},
    {ENTRY(JuiDrag, fling_distance)},
    {ENTRY(JuiDrag, travelled)},
    {ENTRY(JuiDrag, forward)},
    {ENTRY(JuiDrag, pressed)},
    {ENTRY(JuiDrag, dragging)},
    {ENTRY(JuiDrag, gliding)},
    {ENTRY(JuiDrag, extent)},
    {ENTRY(JuiDrag, start_pull)},
    {ENTRY(JuiDrag, over)},
    {ENTRY(JuiDrag, rest)},
    {ENTRY(JuiDrag, speed)},
    {ENTRY(JuiDrag, travel)},
    {ENTRY(JuiDrag, carried_forward)},
    {ENTRY(JuiDrag, flicks)},
    {ENTRY(JuiDrag, gain)},
    {ENTRY(JuiDrag, springing)},
    {ENTRY(JuiDrag, held)},
    {ENTRY(JuiDrag, hovering)},
    {ENTRY(JuiDrag, spring_age)},
    {ENTRY(JuiDrag, spring_place)},
    {ENTRY(JuiDrag, spring_speed)},
    {ENTRY(JuiDrag, thumb)},
    {ENTRY(JuiDrag, undecided)},
    {ENTRY(JuiDrag, bar_across)},
    {ENTRY(JuiDrag, grab)},
    {ENTRY(JuiDrag, bar)},
    {ENTRY(JuiDrag, bar_hold)},
    {ENTRY(JuiDrag, bar_hold_at)},
    {ENTRY(JuiDrag, bar_seen)},
    {ENTRY(JuiDrag, told)},
    {ENTRY(JuiDrag, moved)},
    {ENTRY(JuiDrag, moved_at)},
    {ENTRY(JuiDrag, shown_at)},
    {ENTRY(JuiDrag, mouse)},
    {ENTRY(JuiDrag, mouse_known)},
    {ENTRY(JuiDrag, hover_again)},
    {ENTRY(JuiDrag, hover_due)},
    {ENTRY(JuiDrag, pan)},
    {ENTRY(JuiDrag, bar_was)},
    {ENTRY(JuiDrag, bar_wide_at)},
    {ENTRY(JuiDrag, bar_wide_share)},
    {ENTRY(JuiDrag, bar_was_across)},
    {ENTRY(JuiDrag, bar_wide)},
    {ENTRY(JuiDrag, bar_wide_moving)},
    {ENTRY(JuiDrag, follows)},
    {ENTRY(JuiPress, down)},
    {ENTRY(JuiPress, place)},
    {ENTRY(JuiPress, point)},
    {ENTRY(JuiPress, origin)},
    {ENTRY(JuiPress, part)},
    {ENTRY(JuiPress, armed)},
    {ENTRY(JuiPress, finger)},
    {ENTRY(JuiPress, active)},
    {ENTRY(JuiPress, captured)},
    {ENTRY(JuiPress, unseen)},
    {ENTRY(JuiPress, held)},
    {ENTRY(JuiPress, drawn)},
    {ENTRY(JuiPress, turned)},
    {ENTRY(JuiMeant, place)},
    {ENTRY(JuiMeant, told)},
    {ENTRY(JuiMeant, time)},
    {ENTRY(JuiMeant, told_at)},
    {ENTRY(JuiMeant, act)},
    {ENTRY(JuiMeant, parts)},
    {ENTRY(JuiMeant, changed)},
    {ENTRY(JuiMeant, unsent)},
    {ENTRY(JuiMeant, unseen)},
    {ENTRY(JuiScope, row)},
    {ENTRY(JuiScope, item)},
    {ENTRY(JuiScope, opener_row)},
    {ENTRY(JuiScope, opener_item)},
    {ENTRY(JuiScope, trap)},
    {ENTRY(JuiScope, list)},
    {ENTRY(JuiScope, index)},
    {ENTRY(JuiScope, caret)},
    {ENTRY(JuiScope, anchor)},
    {ENTRY(JuiOpenOverlay, component)},
    {ENTRY(JuiOpenOverlay, item)},
    {ENTRY(JuiOpenOverlay, layer)},
    {ENTRY(JuiOpenOverlay, sequence)},
    {ENTRY(JuiOpenOverlay, since)},
    {ENTRY(JuiOpenOverlay, rested)},
    {ENTRY(JuiPressEffect, place)},
    {ENTRY(JuiPressEffect, point)},
    {ENTRY(JuiPressEffect, down)},
    {ENTRY(JuiPressEffect, lifted)},
    {ENTRY(JuiPressEffect, flags)},
    {ENTRY(JuiDraw, kind)},
    {ENTRY(JuiDraw, point)},
    {ENTRY(JuiDraw, size)},
    {ENTRY(JuiDraw, style)},
    {ENTRY(JuiDraw, text_offset)},
    {ENTRY(JuiDraw, text_length)},
    {ENTRY(JuiDraw, clip)},
    {ENTRY(JuiDraw, node)},
    {ENTRY(JuiMotionKept, index)},
    {ENTRY(JuiMotionKept, draw)},
    {ENTRY(JuiChange, start)},
    {ENTRY(JuiChange, before)},
    {ENTRY(JuiChange, after)},
    {ENTRY(JuiChange, kind)},
    {ENTRY(JuiChange, cause)},
    {ENTRY(JuiTypedField, time)},
    {ENTRY(JuiTypedField, name)},
    {ENTRY(JuiTypedField, surface)},
    {ENTRY(JuiTypedField, before)},
    {ENTRY(JuiTypedField, newest)},
    {ENTRY(JuiTypedField, saved)},
    {ENTRY(JuiTypedField, length)},
    {ENTRY(JuiTypedField, masked)},
    {ENTRY(JuiTypedField, path)},
    {ENTRY(JuiTypedField, chosen)},
    {ENTRY(JuiTyped, over)},
    {ENTRY(JuiTyped, next)},
    {ENTRY(JuiTyped, opened)},
    {ENTRY(JuiTyped, told)},
    {ENTRY(JuiTyped, stale)},
    {ENTRY(JuiTyped, fields)},
    {ENTRY(JuiAwait, since)},
    {ENTRY(JuiAwait, component)},
    {ENTRY(JuiAwait, item)},
    {ENTRY(JuiAwait, length)},
    {ENTRY(JuiAwait, flags)},
    {ENTRY(JuiAwait, path)},
    {ENTRY(JuiTold, cause)},
    {ENTRY(JuiTold, surface)},
    {ENTRY(JuiTold, count)},
    {ENTRY(JuiTold, length)},
    {ENTRY(JuiTold, text)},
    {ENTRY(JuiRouteError, code)},
    {ENTRY(JuiRouteError, surface)},
    {ENTRY(JuiRouteError, ident_length)},
    {ENTRY(JuiRouteError, message_length)},
    {ENTRY(JuiRouteError, ident)},
    {ENTRY(JuiRouteError, message)},
    {ENTRY(JuiRouteEntry, key)},
    {ENTRY(JuiRouteEntry, surface)},
    {ENTRY(JuiRouteEntry, scope)},
    {ENTRY(JuiRouteEntry, state)},
    {ENTRY(JuiRouteEntry, serial)},
    {ENTRY(JuiRouteEntry, age)},
    {ENTRY(JuiRouteEntry, activated)},
    {ENTRY(JuiRouteEntry, program_length)},
    {ENTRY(JuiRouteEntry, value_length)},
    {ENTRY(SnapshotLocal, slot)},
    {ENTRY(SnapshotLocal, item)},
    {ENTRY(SnapshotLocal, length)},
    {ENTRY(SnapshotRoute, index)},
    {ENTRY(SnapshotRoute, entry)},
    {ENTRY(SnapshotRoutes, entries)},
    {ENTRY(SnapshotRoutes, error_used)},
    {ENTRY(SnapshotRoutes, serial_next)},
    {ENTRY(SnapshotRoutes, scope_next)},
    {ENTRY(SnapshotRoutes, clock_now)},
};

enum {
    state_member_count = sizeof state_members / sizeof state_members[0],
    layout_item_count = sizeof layout_items / sizeof layout_items[0],
    layout_field_count = sizeof layout_fields / sizeof layout_fields[0]
};

static const LayoutRecord layout_records[] = {
    {"JuiSnapshotState", 0, sizeof(JuiSnapshotState), _Alignof(JuiSnapshotState)},
    {"JuiSnapshotWindow", 1, sizeof(JuiSnapshotWindow), _Alignof(JuiSnapshotWindow)},
    {"JuiSnapshotHistory", 2, sizeof(JuiSnapshotHistory), _Alignof(JuiSnapshotHistory)},
    {"JuiSnapshotTheme", 3, sizeof(JuiSnapshotTheme), _Alignof(JuiSnapshotTheme)},
    {"JuiSnapshotRow", 4, sizeof(JuiSnapshotRow), _Alignof(JuiSnapshotRow)},
    {"JuiSnapshotItemState", 5, sizeof(JuiSnapshotItemState), _Alignof(JuiSnapshotItemState)},
    {"JuiItemState", 6, sizeof(JuiItemState), _Alignof(JuiItemState)},
    {"JuiAnchor", 7, sizeof(JuiAnchor), _Alignof(JuiAnchor)},
    {"JuiPlace", 8, sizeof(JuiPlace), _Alignof(JuiPlace)},
    {"JuiShift", 9, sizeof(JuiShift), _Alignof(JuiShift)},
    {"JuiPan", 10, sizeof(JuiPan), _Alignof(JuiPan)},
    {"JuiGutter", 11, sizeof(JuiGutter), _Alignof(JuiGutter)},
    {"JuiFocus", 12, sizeof(JuiFocus), _Alignof(JuiFocus)},
    {"JuiDrag", 13, sizeof(JuiDrag), _Alignof(JuiDrag)},
    {"JuiPress", 14, sizeof(JuiPress), _Alignof(JuiPress)},
    {"JuiMeant", 15, sizeof(JuiMeant), _Alignof(JuiMeant)},
    {"JuiScope", 16, sizeof(JuiScope), _Alignof(JuiScope)},
    {"JuiOpenOverlay", 17, sizeof(JuiOpenOverlay), _Alignof(JuiOpenOverlay)},
    {"JuiPressEffect", 18, sizeof(JuiPressEffect), _Alignof(JuiPressEffect)},
    {"JuiDraw", 19, sizeof(JuiDraw), _Alignof(JuiDraw)},
    {"JuiMotionKept", 20, sizeof(JuiMotionKept), _Alignof(JuiMotionKept)},
    {"JuiChange", 21, sizeof(JuiChange), _Alignof(JuiChange)},
    {"JuiTypedField", 22, sizeof(JuiTypedField), _Alignof(JuiTypedField)},
    {"JuiTyped", 23, sizeof(JuiTyped), _Alignof(JuiTyped)},
    {"JuiAwait", 24, sizeof(JuiAwait), _Alignof(JuiAwait)},
    {"JuiTold", 25, sizeof(JuiTold), _Alignof(JuiTold)},
    {"JuiRouteError", 26, sizeof(JuiRouteError), _Alignof(JuiRouteError)},
    {"JuiRouteEntry", 27, offsetof(JuiRouteEntry, program), 4},
    {"SnapshotLocal", 28, sizeof(SnapshotLocal), _Alignof(SnapshotLocal)},
    {"SnapshotRoute", 29, sizeof(SnapshotRoute), _Alignof(SnapshotRoute)},
    {"SnapshotRoutes", 30, sizeof(SnapshotRoutes), _Alignof(SnapshotRoutes)},
};

enum { layout_record_count = sizeof layout_records / sizeof layout_records[0] };

static uint64_t name_hash(const char *name) {
    uint64_t hash = 0;
    size_t length = strlen(name);
    for (uint32_t i = 0; i < test_name_bytes; i++) {
        hash = hash * hash_prime + (i < length ? (uint8_t)name[i] : 0);
    }
    return hash;
}

static uint64_t place_hash(uint32_t offset, uint32_t size) {
    return ((uint64_t)offset * hash_prime + size) * hash_prime + 1;
}

static uint32_t tag_of(const char *owner) {
    for (uint32_t i = 1; i < layout_record_count; i++) {
        if (strcmp(layout_records[i].name, owner) == 0) {
            return layout_records[i].tag;
        }
    }
    return 0;
}

static uint64_t field_hash(const LayoutField *field) {
    uint64_t name = field->owner == 0 ? name_hash(field->name) : name_hash(field->name) * hash_prime + tag_of(field->owner);
    return name * place_hash(field->offset, field->size);
}

static uint64_t computed_layout_hash(void) {
    uint64_t hash = name_hash("values in one entry");
    for (uint32_t i = 0; i < state_member_count; i++) {
        hash += field_hash(&state_members[i]);
    }
    for (uint32_t i = 0; i < layout_item_count; i++) {
        hash += name_hash(layout_items[i].name) * place_hash(0, layout_items[i].size);
    }
    for (uint32_t i = 1; i < layout_record_count; i++) {
        hash += name_hash(layout_records[i].name) * layout_records[i].tag;
    }
    for (uint32_t i = 0; i < layout_field_count; i++) {
        hash += field_hash(&layout_fields[i]);
    }
    return hash;
}

static void check_packed(ctest_t *test, const LayoutRecord *record, const LayoutField *fields, uint32_t count) {
    uint32_t end = 0;
    for (uint32_t i = 0; i < count; i++) {
        const LayoutField *field = &fields[i];
        uint32_t next = (end + field->alignment - 1) / field->alignment * field->alignment;
        CHECK_EQ_U64(test, field->offset, next);
        end = field->offset + field->size;
    }
    uint32_t padded = (end + record->alignment - 1) / record->alignment * record->alignment;
    CHECK_EQ_U64(test, padded, record->size);
}

static void every_member_and_element_field_is_listed(ctest_t *test) {
    uint32_t cursor = 0;
    check_packed(test, &layout_records[0], state_members, state_member_count);
    for (uint32_t i = 1; i < layout_record_count; i++) {
        const LayoutRecord *record = &layout_records[i];
        uint32_t start = cursor;
        while (cursor < layout_field_count && strcmp(layout_fields[cursor].owner, record->name) == 0) {
            cursor++;
        }
        CHECK(test, cursor > start);
        check_packed(test, record, &layout_fields[start], cursor - start);
    }
    CHECK_EQ_U64(test, cursor, layout_field_count);
}

static void layout_marker_matches_the_layout(ctest_t *test) {
    for (uint32_t i = 0; i < state_member_count; i++) {
        CHECK(test, strlen(state_members[i].name) <= test_name_bytes);
    }
    for (uint32_t i = 0; i < layout_field_count; i++) {
        CHECK(test, strlen(layout_fields[i].owner) <= test_name_bytes);
        CHECK(test, strlen(layout_fields[i].name) <= test_name_bytes);
    }
    CHECK_EQ_U64(test, jui_snapshot_layout_hash, computed_layout_hash());
}

static void check_other(ctest_t *test, LayoutField *list, uint32_t index, LayoutField changed) {
    LayoutField kept = list[index];
    list[index] = changed;
    CHECK(test, computed_layout_hash() != jui_snapshot_layout_hash);
    list[index] = kept;
}

static void check_list_changes(ctest_t *test, LayoutField *list, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        LayoutField field = list[i];
        check_other(test, list, i, (LayoutField){field.owner, "renamed", field.offset, field.size, field.alignment});
        check_other(test, list, i, (LayoutField){field.owner, field.name, field.offset + 4, field.size, field.alignment});
        check_other(test, list, i, (LayoutField){field.owner, field.name, field.offset, field.size + 4, field.alignment});
        check_other(test, list, i, (LayoutField){field.owner, field.name, field.offset, 0, field.alignment});
    }
}

static void every_change_of_a_member_changes_the_marker(ctest_t *test) {
    check_list_changes(test, state_members, state_member_count);
    check_list_changes(test, layout_fields, layout_field_count);
    for (uint32_t i = 0; i < layout_item_count; i++) {
        LayoutItem kept = layout_items[i];
        layout_items[i].size = kept.size + 4;
        CHECK(test, computed_layout_hash() != jui_snapshot_layout_hash);
        layout_items[i] = kept;
    }
}

static void check_swaps(ctest_t *test, LayoutField *list, uint32_t count) {
    for (uint32_t i = 1; i < count; i++) {
        bool same_owner = list[i].owner == list[i - 1].owner ||
                          (list[i].owner != 0 && list[i - 1].owner != 0 && strcmp(list[i].owner, list[i - 1].owner) == 0);
        if (same_owner) {
            const char *name = list[i].name;
            list[i].name = list[i - 1].name;
            list[i - 1].name = name;
            CHECK(test, computed_layout_hash() != jui_snapshot_layout_hash);
            list[i - 1].name = list[i].name;
            list[i].name = name;
        }
    }
}

static void swapped_members_change_the_marker(ctest_t *test) {
    check_swaps(test, state_members, state_member_count);
    check_swaps(test, layout_fields, layout_field_count);
    CHECK_EQ_U64(test, computed_layout_hash(), jui_snapshot_layout_hash);
}

CTEST_SUITE("snapshot_layout",
            { "every_member_and_element_field_is_listed", every_member_and_element_field_is_listed },
            { "layout_marker_matches_the_layout", layout_marker_matches_the_layout },
            { "every_change_of_a_member_changes_the_marker", every_change_of_a_member_changes_the_marker },
            { "swapped_members_change_the_marker", swapped_members_change_the_marker })
