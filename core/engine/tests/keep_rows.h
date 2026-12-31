#ifndef JUI_CORE_ENGINE_TESTS_KEEP_ROWS_H
#define JUI_CORE_ENGINE_TESTS_KEEP_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum {
    slot_root,
    slot_rows,
    slot_item,
    slot_line,
    slot_head,
    slot_foot = slot_head + 4,
    slot_total = slot_foot + 4,
    row_cap = 100,
    part_cap = 512,
    name_step = 10,
    first_name = 100,
    new_name = 500,
    screen_width = 300,
    screen_height = 400,
    nowhere = 100000
};

typedef enum {
    shape_list,
    shape_column,
    shape_page,
    shape_last
} Shape;

typedef struct {
    Shape shape;
    uint32_t rows;
    uint32_t page;
    uint32_t list;
} Opening;

typedef struct {
    uint32_t names[row_cap];
    uint32_t lines[row_cap];
    uint32_t count;
} Model;

typedef struct {
    uint32_t name;
    int64_t top;
    int64_t end;
    bool whole;
} Part;

typedef struct {
    Part parts[part_cap];
    uint32_t count;
} Picture;

typedef enum {
    change_front,
    change_front_ten,
    change_drop_front,
    change_grow_front,
    change_near,
    change_drop_cut,
    change_grow_cut,
    change_shrink_cut,
    change_drop_held,
    change_drop_two,
    change_drop_seen,
    change_drop_above_and_held,
    change_total
} Change;

extern JuiEngine engine;
extern Model model;

void put_model(void);
void put_rows(const Opening *opening);
void insert_row(uint32_t index, uint32_t lines);
void open_page(const Opening *opening);
void look(const Opening *opening, Picture *picture);
const Part *part_of(const Picture *picture, uint32_t name);
const Part *held_of(const Picture *picture);
void change_rows(const Picture *picture, Change change);

#endif
