#include "text/font/font.h"

enum {
    word_bytes = 2,
    long_bytes = 4,
    header_bytes = 10,
    axis_count = 2,
    axis_column = 0,
    axis_row = 1,
    flag_on_curve = 1,
    flag_short_column = 2,
    flag_short_row = 4,
    flag_repeat = 8,
    flag_same_column = 16,
    flag_same_row = 32,
    component_words = 1,
    component_offsets = 2,
    component_scale = 8,
    component_more = 32,
    component_scales = 64,
    component_matrix = 128,
};

static const uint32_t byte_sign = 0x80u;
static const int32_t byte_span = 0x100;
static const uint32_t transform_flags = component_scale | component_scales | component_matrix;

struct cursor {
    const struct font_face *face;
    uint32_t offset;
    bool failed;
};

struct pending {
    uint32_t start;
    uint32_t record;
    int32_t shift[axis_count];
    bool composite;
};

struct walk {
    struct pending stack[font_component_depth];
    uint32_t depth;
    bool failed;
};

static uint32_t take16(struct cursor *cursor) {
    uint32_t value = font_read16(cursor->face, cursor->offset);
    cursor->failed = cursor->failed || cursor->offset >= cursor->face->size;
    cursor->offset += word_bytes;
    return value;
}

static uint32_t take8(struct cursor *cursor) {
    cursor->failed = cursor->failed || cursor->offset >= cursor->face->size;
    uint32_t value = cursor->failed ? 0 : cursor->face->bytes[cursor->offset];
    cursor->offset++;
    return value;
}

static int32_t signed8(uint32_t value) {
    return (value & byte_sign) != 0 ? (int32_t)value - byte_span : (int32_t)value;
}

static int32_t signed16(struct cursor *cursor) {
    int32_t value = font_signed16(cursor->face, cursor->offset);
    take16(cursor);
    return value;
}

static uint32_t glyph_location(const struct font_face *face, uint32_t glyph) {
    if (face->long_locations) {
        return font_read32(face, face->glyph_locations + glyph * long_bytes);
    }
    return font_read16(face, face->glyph_locations + glyph * word_bytes) * word_bytes;
}

static uint32_t glyph_start(const struct font_face *face, uint32_t glyph) {
    if (glyph >= face->glyph_count) {
        return 0;
    }
    uint32_t start = glyph_location(face, glyph);
    uint32_t end = glyph_location(face, glyph + 1);
    return end > start && start < face->size - face->glyph_data ? face->glyph_data + start : 0;
}

static void read_flags(struct cursor *cursor, struct font_outline *outline, uint32_t first) {
    uint32_t index = first;
    while (index < outline->point_count && !cursor->failed) {
        uint32_t flag = take8(cursor);
        uint32_t repeat = (flag & flag_repeat) != 0 ? take8(cursor) : 0;
        for (uint32_t copy = 0; copy <= repeat && index < outline->point_count; copy++) {
            outline->flags[index] = flag;
            outline->on_curve[index] = (flag & flag_on_curve) != 0;
            index++;
        }
    }
}

static int32_t read_delta(struct cursor *cursor, uint32_t flag, uint32_t short_flag, uint32_t same_flag) {
    if ((flag & short_flag) != 0) {
        int32_t value = (int32_t)take8(cursor);
        return (flag & same_flag) != 0 ? value : -value;
    }
    return (flag & same_flag) != 0 ? 0 : signed16(cursor);
}

struct simple_glyph {
    struct cursor cursor;
    struct font_outline *outline;
    const struct pending *entry;
    uint32_t first;
};

static void read_axis(struct simple_glyph *glyph, uint32_t axis) {
    uint32_t short_flag = axis == axis_column ? flag_short_column : flag_short_row;
    uint32_t same_flag = axis == axis_column ? flag_same_column : flag_same_row;
    struct font_outline *outline = glyph->outline;
    int32_t *values = axis == axis_column ? outline->columns : outline->rows;
    int32_t value = glyph->entry->shift[axis];
    for (uint32_t index = glyph->first; index < outline->point_count; index++) {
        value += read_delta(&glyph->cursor, outline->flags[index], short_flag, same_flag);
        values[index] = value;
    }
}

static bool read_ends(struct simple_glyph *glyph, uint32_t contours) {
    struct font_outline *outline = glyph->outline;
    if (outline->contour_count + contours > font_contour_capacity) {
        return false;
    }
    for (uint32_t index = 0; index < contours; index++) {
        outline->ends[outline->contour_count] = glyph->first + take16(&glyph->cursor);
        outline->contour_count++;
    }
    uint32_t last = outline->ends[outline->contour_count - 1];
    return last >= glyph->first && last < font_point_capacity;
}

static bool read_simple(const struct font_face *face, const struct pending *entry, uint32_t contours, struct font_outline *outline) {
    struct simple_glyph glyph = {{face, entry->start + header_bytes, false}, outline, entry, outline->point_count};
    if (!read_ends(&glyph, contours)) {
        return false;
    }
    outline->point_count = outline->ends[outline->contour_count - 1] + 1;
    glyph.cursor.offset += take16(&glyph.cursor);
    read_flags(&glyph.cursor, outline, glyph.first);
    read_axis(&glyph, axis_column);
    read_axis(&glyph, axis_row);
    return !glyph.cursor.failed;
}

static void push_glyph(struct walk *walk, const struct font_face *face, uint32_t glyph, const int32_t shift[axis_count]) {
    if (walk->depth >= font_component_depth) {
        walk->failed = true;
        return;
    }
    struct pending *entry = &walk->stack[walk->depth];
    *entry = (struct pending){.start = glyph_start(face, glyph), .shift = {shift[axis_column], shift[axis_row]}};
    walk->depth++;
}

static void read_offsets(struct cursor *cursor, uint32_t flags, int32_t offset[axis_count]) {
    if ((flags & component_words) != 0) {
        offset[axis_column] = signed16(cursor);
        offset[axis_row] = signed16(cursor);
        return;
    }
    offset[axis_column] = signed8(take8(cursor));
    offset[axis_row] = signed8(take8(cursor));
}

static void next_component(struct walk *walk, const struct font_face *face) {
    struct pending *entry = &walk->stack[walk->depth - 1];
    struct cursor cursor = {face, entry->record, false};
    uint32_t flags = take16(&cursor);
    uint32_t glyph = take16(&cursor);
    int32_t offset[axis_count];
    read_offsets(&cursor, flags, offset);
    if ((flags & transform_flags) != 0 || (flags & component_offsets) == 0 || cursor.failed) {
        walk->failed = true;
        return;
    }
    int32_t shift[axis_count] = {entry->shift[axis_column] + offset[axis_column], entry->shift[axis_row] + offset[axis_row]};
    entry->record = cursor.offset;
    if ((flags & component_more) == 0) {
        walk->depth--;
    }
    push_glyph(walk, face, glyph, shift);
}

static void open_glyph(struct walk *walk, const struct font_face *face, struct font_outline *outline) {
    struct pending *entry = &walk->stack[walk->depth - 1];
    if (entry->start == 0) {
        walk->depth--;
        return;
    }
    int32_t contours = font_signed16(face, entry->start);
    if (contours < 0) {
        entry->composite = true;
        entry->record = entry->start + header_bytes;
        return;
    }
    walk->depth--;
    if (contours > 0 && !read_simple(face, entry, (uint32_t)contours, outline)) {
        walk->failed = true;
    }
}

bool font_read_outline(const struct font_face *face, uint32_t glyph, struct font_outline *outline) {
    static const int32_t origin[axis_count] = {0, 0};
    struct walk walk = {.depth = 0, .failed = false};
    outline->point_count = 0;
    outline->contour_count = 0;
    push_glyph(&walk, face, glyph, origin);
    while (walk.depth > 0 && !walk.failed) {
        if (walk.stack[walk.depth - 1].composite) {
            next_component(&walk, face);
        } else {
            open_glyph(&walk, face, outline);
        }
    }
    return !walk.failed;
}
