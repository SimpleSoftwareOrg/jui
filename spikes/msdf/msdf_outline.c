#include "msdf_glyph.h"

enum {
    on_curve_flag = 1,
    short_column_flag = 2,
    short_row_flag = 4,
    repeat_flag = 8,
    same_column_flag = 16,
    same_row_flag = 32,
    word_arguments_flag = 1,
    offset_arguments_flag = 2,
    single_scale_flag = 8,
    more_components_flag = 32,
    double_scale_flag = 64,
    matrix_flag = 128,
    component_depth_limit = 8
};

struct byte_cursor {
    const unsigned char *bytes;
    int offset;
};

static int read_unsigned(struct byte_cursor *cursor)
{
    int value = cursor->bytes[cursor->offset] * 256 + cursor->bytes[cursor->offset + 1];
    cursor->offset += 2;
    return value;
}

static int read_signed(struct byte_cursor *cursor)
{
    int value = read_unsigned(cursor);
    return value >= 32768 ? value - 65536 : value;
}

static int read_byte(struct byte_cursor *cursor)
{
    cursor->offset += 1;
    return cursor->bytes[cursor->offset - 1];
}

static int glyph_offset(const stbtt_fontinfo *font, int glyph)
{
    const unsigned char *loca = font->data + font->loca;
    int first, second;
    if (glyph < 0 || glyph >= font->numGlyphs) {
        return -1;
    }
    if (font->indexToLocFormat == 0) {
        first = (loca[glyph * 2] * 256 + loca[glyph * 2 + 1]) * 2;
        second = (loca[glyph * 2 + 2] * 256 + loca[glyph * 2 + 3]) * 2;
    } else {
        first = (int)(((unsigned)loca[glyph * 4] << 24) | ((unsigned)loca[glyph * 4 + 1] << 16) |
                      ((unsigned)loca[glyph * 4 + 2] << 8) | loca[glyph * 4 + 3]);
        second = (int)(((unsigned)loca[glyph * 4 + 4] << 24) | ((unsigned)loca[glyph * 4 + 5] << 16) |
                       ((unsigned)loca[glyph * 4 + 6] << 8) | loca[glyph * 4 + 7]);
    }
    return first == second ? -1 : font->glyf + first;
}

static void read_flags(struct msdf_raw_outline *raw, struct byte_cursor *cursor)
{
    int index = 0, repeat, flag;
    while (index < raw->point_count) {
        flag = read_byte(cursor);
        repeat = flag & repeat_flag ? read_byte(cursor) : 0;
        while (repeat >= 0 && index < raw->point_count) {
            raw->flags[index++] = (unsigned char)flag;
            repeat -= 1;
        }
    }
}

static int read_delta(struct byte_cursor *cursor, int flag, int short_flag, int same_flag)
{
    int value;
    if (flag & short_flag) {
        value = read_byte(cursor);
        return flag & same_flag ? value : -value;
    }
    return flag & same_flag ? 0 : read_signed(cursor);
}

static void read_coordinates(struct msdf_raw_outline *raw, struct byte_cursor *cursor, int column, int row)
{
    int index, value = column;
    for (index = 0; index < raw->point_count; index += 1) {
        value += read_delta(cursor, raw->flags[index], short_column_flag, same_column_flag);
        raw->columns[index] = (short)value;
    }
    value = row;
    for (index = 0; index < raw->point_count; index += 1) {
        value += read_delta(cursor, raw->flags[index], short_row_flag, same_row_flag);
        raw->rows[index] = (short)value;
    }
}

static void record_point(struct msdf_glyph_job *job, int point, int before, int after)
{
    struct msdf_explicit_point *entry;
    const struct msdf_raw_outline *raw = &job->raw;
    if (job->explicit_count >= MSDF_SEGMENT_CAPACITY) {
        return;
    }
    entry = &job->explicit_points[job->explicit_count++];
    entry->point[0] = raw->columns[point];
    entry->point[1] = raw->rows[point];
    entry->before[0] = raw->columns[before];
    entry->before[1] = raw->rows[before];
    entry->after[0] = raw->columns[after];
    entry->after[1] = raw->rows[after];
}

static void record_contour(struct msdf_glyph_job *job, int first, int last)
{
    const unsigned char *flags = job->raw.flags;
    int index, before, after;
    for (index = first; index <= last; index += 1) {
        before = index == first ? last : index - 1;
        after = index == last ? first : index + 1;
        if ((flags[index] & on_curve_flag) && !(flags[before] & on_curve_flag) && !(flags[after] & on_curve_flag)) {
            record_point(job, index, before, after);
        }
    }
}

static int collect_simple(struct msdf_glyph_job *job, struct byte_cursor *cursor, int contours, const int shift[2])
{
    struct msdf_raw_outline *raw = &job->raw;
    int index, first = 0;
    for (index = 0; index < contours; index += 1) {
        raw->ends[index] = (unsigned short)read_unsigned(cursor);
    }
    raw->point_count = raw->ends[contours - 1] + 1;
    if (raw->point_count > MSDF_SEGMENT_CAPACITY) {
        return -1;
    }
    cursor->offset += read_unsigned(cursor);
    read_flags(raw, cursor);
    read_coordinates(raw, cursor, shift[0], shift[1]);
    for (index = 0; index < contours; index += 1) {
        record_contour(job, first, raw->ends[index]);
        first = raw->ends[index] + 1;
    }
    return 0;
}

static int collect_glyph(struct msdf_glyph_job *job, int glyph, const int shift[2], int depth);

static int collect_component(struct msdf_glyph_job *job, struct byte_cursor *cursor, const int shift[2], int depth)
{
    int flags = read_unsigned(cursor), glyph = read_unsigned(cursor), offset[2];
    if (flags & word_arguments_flag) {
        offset[0] = read_signed(cursor);
        offset[1] = read_signed(cursor);
    } else {
        offset[0] = (signed char)read_byte(cursor);
        offset[1] = (signed char)read_byte(cursor);
    }
    cursor->offset += flags & single_scale_flag ? 2 : flags & double_scale_flag ? 4 : flags & matrix_flag ? 8 : 0;
    offset[0] += shift[0];
    offset[1] += shift[1];
    if ((flags & offset_arguments_flag) && !(flags & (single_scale_flag | double_scale_flag | matrix_flag))) {
        if (collect_glyph(job, glyph, offset, depth + 1)) {
            return -1;
        }
    }
    return flags & more_components_flag;
}

static int collect_glyph(struct msdf_glyph_job *job, int glyph, const int shift[2], int depth)
{
    struct byte_cursor cursor;
    int contours, more;
    cursor.bytes = job->font.data;
    cursor.offset = glyph_offset(&job->font, glyph);
    if (cursor.offset < 0 || depth > component_depth_limit) {
        return 0;
    }
    contours = read_signed(&cursor);
    cursor.offset += 8;
    if (contours > 0) {
        return collect_simple(job, &cursor, contours, shift);
    }
    do {
        more = collect_component(job, &cursor, shift, depth);
    } while (more > 0);
    return more < 0 ? -1 : 0;
}

int msdf_glyph_collect_explicit(struct msdf_glyph_job *job, int glyph)
{
    static const int origin[2] = { 0, 0 };
    job->explicit_count = 0;
    return collect_glyph(job, glyph, origin, 0);
}

static int same_pair(const short first[2], const short second[2])
{
    return first[0] == second[0] && first[1] == second[1];
}

int msdf_glyph_is_explicit(const struct msdf_glyph_job *job, const short point[2], const short before[2],
                           const short after[2])
{
    const struct msdf_explicit_point *entry;
    int index;
    for (index = 0; index < job->explicit_count; index += 1) {
        entry = &job->explicit_points[index];
        if (same_pair(entry->point, point) && same_pair(entry->before, before) && same_pair(entry->after, after)) {
            return 1;
        }
    }
    return 0;
}
