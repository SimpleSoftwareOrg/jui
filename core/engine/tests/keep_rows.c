#include "keep_rows.h"

#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "kit.h"

enum {
    texts_beside = 4,
    path_bytes = 48
};

JuiEngine engine;
Model model;
static uint32_t next_name;

void put_model(void) {
    char path[path_bytes];
    kit_data_length(&engine, "/rows", model.count);
    for (uint32_t i = 0; i < model.count; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, model.names[i]);
        snprintf(path, sizeof path, "/rows/%u/lines", i);
        kit_data_length(&engine, path, model.lines[i]);
    }
}

void insert_row(uint32_t index, uint32_t lines) {
    memmove(&model.names[index + 1], &model.names[index], (model.count - index) * sizeof *model.names);
    memmove(&model.lines[index + 1], &model.lines[index], (model.count - index) * sizeof *model.lines);
    model.names[index] = next_name++;
    model.lines[index] = lines;
    model.count++;
}

static void remove_rows(uint32_t index, uint32_t count) {
    count = index + count > model.count ? model.count - index : count;
    model.count -= count;
    memmove(&model.names[index], &model.names[index + count], (model.count - index) * sizeof *model.names);
    memmove(&model.lines[index], &model.lines[index + count], (model.count - index) * sizeof *model.lines);
}

static uint32_t put_texts(uint32_t *slots, uint32_t count, uint32_t from) {
    for (uint32_t i = 0; i < texts_beside; i++) {
        char name[path_bytes];
        snprintf(name, sizeof name, "text%u", from + i);
        kit_component(&engine, from + i, name, "Text");
        kit_text(&engine, from + i, "text", "Beside the rows");
        slots[count + i] = from + i;
    }
    return count + texts_beside;
}

static void put_page(const Opening *opening) {
    uint32_t slots[2 * texts_beside + 1];
    uint32_t count = put_texts(slots, 0, slot_head);
    kit_component(&engine, slot_rows, "rows", "List");
    kit_template(&engine, slot_rows, slot_item, "/rows");
    slots[count++] = slot_rows;
    count = opening->shape == shape_page ? put_texts(slots, count, slot_foot) : count;
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, slots, count);
}

void put_rows(const Opening *opening) {
    kit_component(&engine, slot_item, "item", "Column");
    kit_template(&engine, slot_item, slot_line, "lines");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "Line");
    if (opening->shape == shape_page || opening->shape == shape_last) {
        put_page(opening);
        return;
    }
    kit_component(&engine, slot_root, "root", opening->shape == shape_list ? "List" : "Column");
    kit_template(&engine, slot_root, slot_item, "/rows");
}

static uint32_t list_slot(const Opening *opening) {
    return opening->shape == shape_page || opening->shape == shape_last ? slot_rows : slot_root;
}

static void scroll_to(uint32_t slot, uint32_t offset) {
    const JuiAnchor none = {0, 0, 0, 0};
    if (offset > 0) {
        jui_frame_keep_scroll(&engine, kit_node_of(&engine, slot), offset, &none);
        kit_viewport(&engine, screen_width, screen_height);
        jui_engine_frame(&engine);
    }
}

void open_page(const Opening *opening) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    model.count = opening->rows;
    next_name = new_name;
    for (uint32_t i = 0; i < model.count; i++) {
        model.names[i] = first_name + i;
        model.lines[i] = 1 + i * 7 % 3;
    }
    put_rows(opening);
    put_model();
    jui_engine_frame(&engine);
    scroll_to(slot_root, opening->page);
    if (list_slot(opening) != slot_root) {
        scroll_to(slot_rows, opening->list);
    }
}

static void add_part(Picture *picture, uint32_t node, uint32_t name) {
    JuiRect shown = {engine.frame.point[node], engine.frame.size[node]};
    int64_t top = (int64_t)sdk_top(engine.frame.point[node]) - jui_frame_content_shift(&engine.frame, node).down;
    int64_t size = sdk_height(engine.frame.size[node]);
    bool seen = !jui_frame_hidden(&engine.frame, node) && jui_frame_shown_rect(&engine.frame, node, &shown);
    if (seen && top < screen_height && top + size > 0) {
        bool begins = top >= 0 && sdk_top(shown.point) == top;
        picture->parts[picture->count++] = (Part){name, top, top + size, begins};
    }
}

static void add_row(Picture *picture, uint32_t node) {
    const JuiFrame *frame = &engine.frame;
    uint32_t name = model.names[frame->index[node]] * name_step;
    add_part(picture, node, name);
    for (uint32_t i = 0; i < frame->count[node]; i++) {
        add_part(picture, frame->first[node] + i, name + 1 + i);
    }
}

void look(const Opening *opening, Picture *picture) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, list_slot(opening));
    picture->count = 0;
    if (list != 0) {
        add_part(picture, list, slot_rows);
    }
    for (uint32_t slot = slot_head; list != 0 && slot < slot_total; slot++) {
        uint32_t node = kit_node_of(&engine, slot);
        if (node != jui_row_none) {
            add_part(picture, node, slot);
        }
    }
    for (uint32_t node = frame->first[list]; node < frame->first[list] + frame->count[list]; node++) {
        add_row(picture, node);
    }
}

const Part *part_of(const Picture *picture, uint32_t name) {
    for (uint32_t i = 0; i < picture->count; i++) {
        if (picture->parts[i].name == name) {
            return &picture->parts[i];
        }
    }
    return 0;
}

static bool still_there(uint32_t name) {
    bool there = name < slot_total;
    for (uint32_t i = 0; i < model.count; i++) {
        there = there || (model.names[i] == name / name_step && name % name_step <= model.lines[i]);
    }
    return there;
}

const Part *held_of(const Picture *picture) {
    const Part *held = 0;
    for (uint32_t i = 0; i < picture->count; i++) {
        const Part *part = &picture->parts[i];
        bool better = part->whole && still_there(part->name) && (held == 0 || part->top < held->top);
        held = better ? part : held;
    }
    return held;
}

static uint32_t row_of(uint32_t name) {
    uint32_t index = 0;
    while (index < model.count && model.names[index] != name / name_step) {
        index++;
    }
    return index;
}

static uint32_t first_row(const Picture *picture, bool whole) {
    uint32_t first = model.count;
    for (uint32_t i = 0; i < picture->count; i++) {
        uint32_t index = picture->parts[i].name % name_step == 0 ? row_of(picture->parts[i].name) : model.count;
        first = index < first && (picture->parts[i].whole || !whole) ? index : first;
    }
    return first;
}

static void lines_at(uint32_t index, uint32_t lines) {
    model.lines[index] = lines;
}

static void insert_ten(void) {
    for (uint32_t i = 0; i < 10; i++) {
        insert_row(0, 2);
    }
}

static void change_above(uint32_t held, Change change) {
    switch (change) {
    case change_front: insert_row(0, 2); break;
    case change_front_ten: insert_ten(); break;
    case change_drop_front: remove_rows(0, 1); break;
    case change_grow_front: lines_at(0, model.lines[0] % 6 + 3); break;
    case change_near: insert_row(held, 2); break;
    default: remove_rows(0, held + 1); break;
    }
}

static void change_in_sight(uint32_t cut, uint32_t held, Change change) {
    switch (change) {
    case change_drop_cut: remove_rows(cut, 1); break;
    case change_grow_cut: lines_at(cut, model.lines[cut] % 7 + 2); break;
    case change_shrink_cut: lines_at(cut, 1); break;
    case change_drop_held: remove_rows(held, 1); break;
    case change_drop_two: remove_rows(held, 2); break;
    default: remove_rows(held, 5); break;
    }
}

void change_rows(const Picture *picture, Change change) {
    uint32_t cut = first_row(picture, false);
    uint32_t held = first_row(picture, true);
    cut = cut == model.count ? 0 : cut;
    held = held == model.count ? cut : held;
    if (change >= change_drop_cut && change < change_drop_above_and_held) {
        change_in_sight(cut, held, change);
    } else {
        change_above(held, change);
    }
    put_model();
}

