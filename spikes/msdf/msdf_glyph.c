#include "msdf_glyph.h"

enum { arena_alignment = 8 };

struct glyph_bounds {
    int left;
    int bottom;
    int right;
    int top;
};

void *msdf_arena_allocate(void *arena_pointer, size_t size)
{
    struct msdf_arena *arena = arena_pointer;
    size_t start = (arena->top + arena_alignment - 1) & ~(size_t)(arena_alignment - 1);
    if (start + size > MSDF_ARENA_CAPACITY) {
        arena->failures += 1;
        return 0;
    }
    arena->top = start + size;
    arena->peak = arena->top > arena->peak ? arena->top : arena->peak;
    return arena->bytes + start;
}

static double ceiling_of(double value)
{
    double truncated = (double)(long long)value;
    return truncated < value ? truncated + 1.0 : truncated;
}

int msdf_glyph_open(struct msdf_glyph_job *job, const unsigned char *font_bytes, double glyph_pixels, double range)
{
    const unsigned char *head;
    job->arena.top = 0;
    job->arena.peak = 0;
    job->arena.failures = 0;
    if (!stbtt_InitFont(&job->font, font_bytes, stbtt_GetFontOffsetForIndex(font_bytes, 0))) {
        return -1;
    }
    job->font.userdata = &job->arena;
    head = job->font.data + job->font.head;
    job->units_per_em = (double)(head[18] * 256 + head[19]);
    job->glyph_pixels = glyph_pixels;
    job->range = range;
    return 0;
}

static void include_point(struct glyph_bounds *bounds, int column, int row)
{
    bounds->left = column < bounds->left ? column : bounds->left;
    bounds->right = column > bounds->right ? column : bounds->right;
    bounds->bottom = row < bounds->bottom ? row : bounds->bottom;
    bounds->top = row > bounds->top ? row : bounds->top;
}

static struct glyph_bounds outline_bounds(const stbtt_vertex *vertices, int count)
{
    struct glyph_bounds bounds = { 32767, 32767, -32768, -32768 };
    int i;
    for (i = 0; i < count; i += 1) {
        include_point(&bounds, vertices[i].x, vertices[i].y);
        if (vertices[i].type == STBTT_vcurve) {
            include_point(&bounds, vertices[i].cx, vertices[i].cy);
        }
    }
    return bounds;
}

static void place_tile(struct msdf_glyph_job *job, struct glyph_bounds bounds)
{
    double scale = job->glyph_pixels / job->units_per_em, margin = job->range / 2.0;
    struct msdf_glyph_box *box = &job->box;
    box->width = (int)ceiling_of(((double)bounds.right - (double)bounds.left) * scale + job->range);
    box->height = (int)ceiling_of(((double)bounds.top - (double)bounds.bottom) * scale + job->range);
    job->translation.horizontal = margin - (double)bounds.left * scale;
    job->translation.vertical = margin - (double)bounds.bottom * scale;
    box->plane_left = (double)bounds.left / job->units_per_em - margin / job->glyph_pixels;
    box->plane_bottom = (double)bounds.bottom / job->units_per_em - margin / job->glyph_pixels;
    box->plane_right = box->plane_left + (double)box->width / job->glyph_pixels;
    box->plane_top = box->plane_bottom + (double)box->height / job->glyph_pixels;
}

int msdf_glyph_measure(struct msdf_glyph_job *job, int glyph)
{
    struct glyph_bounds bounds;
    int bearing;
    job->arena.top = 0;
    job->box.inked = 0;
    job->box.width = 0;
    job->box.height = 0;
    stbtt_GetGlyphHMetrics(&job->font, glyph, &job->box.advance, &bearing);
    job->vertex_count = stbtt_GetGlyphShape(&job->font, glyph, &job->vertices);
    if (job->arena.failures) {
        return -1;
    }
    if (job->vertex_count <= 0) {
        return 0;
    }
    if (msdf_glyph_collect_explicit(job, glyph)) {
        return -1;
    }
    bounds = outline_bounds(job->vertices, job->vertex_count);
    if (bounds.right <= bounds.left || bounds.top <= bounds.bottom) {
        return 0;
    }
    job->box.inked = 1;
    place_tile(job, bounds);
    return 0;
}

static struct msdf_point vertex_point(int column, int row)
{
    struct msdf_point point;
    point.horizontal = (double)column;
    point.vertical = (double)row;
    return point;
}

static struct msdf_point point_make_half(int column_sum, int row_sum)
{
    struct msdf_point point;
    point.horizontal = (double)column_sum * 0.5;
    point.vertical = (double)row_sum * 0.5;
    return point;
}

static int floor_half(int sum)
{
    return sum >= 0 ? sum / 2 : -((1 - sum) / 2);
}

static const stbtt_vertex *incoming_curve(const stbtt_vertex *vertices, int index, int first, int last)
{
    int previous = index == first ? last : index;
    return vertices[previous].type == STBTT_vcurve ? &vertices[previous] : 0;
}

static const stbtt_vertex *outgoing_curve(const stbtt_vertex *vertices, int index, int first, int last)
{
    int next = index == last ? first + 1 : index + 1;
    return next <= last && vertices[next].type == STBTT_vcurve ? &vertices[next] : 0;
}

static int is_implied(const struct msdf_glyph_job *job, const stbtt_vertex *vertex, const stbtt_vertex *before,
                      const stbtt_vertex *after)
{
    short point[2], incoming[2], outgoing[2];
    if (vertex->x != floor_half(before->cx + after->cx) || vertex->y != floor_half(before->cy + after->cy)) {
        return 0;
    }
    point[0] = vertex->x;
    point[1] = vertex->y;
    incoming[0] = before->cx;
    incoming[1] = before->cy;
    outgoing[0] = after->cx;
    outgoing[1] = after->cy;
    return !msdf_glyph_is_explicit(job, point, incoming, outgoing);
}

static struct msdf_point on_curve_point(const struct msdf_glyph_job *job, int index, const int bounds[2])
{
    const stbtt_vertex *before = incoming_curve(job->vertices, index, bounds[0], bounds[1]);
    const stbtt_vertex *after = outgoing_curve(job->vertices, index, bounds[0], bounds[1]);
    const stbtt_vertex *vertex = &job->vertices[index];
    if (before && after && is_implied(job, vertex, before, after)) {
        return point_make_half(before->cx + after->cx, before->cy + after->cy);
    }
    return vertex_point(vertex->x, vertex->y);
}

static int contour_last(const stbtt_vertex *vertices, int first, int count)
{
    int last = first;
    while (last + 1 < count && vertices[last + 1].type != STBTT_vmove) {
        last += 1;
    }
    return last;
}

static int feed_vertex(struct msdf_glyph_job *job, int index, const int bounds[2])
{
    struct msdf_shape *shape = &job->shape;
    const stbtt_vertex *vertex = &job->vertices[index];
    struct msdf_point point = on_curve_point(job, index, bounds);
    switch (vertex->type) {
    case STBTT_vmove:
        msdf_shape_move(shape, point);
        return 0;
    case STBTT_vline:
        msdf_shape_line(shape, point);
        return 0;
    case STBTT_vcurve:
        msdf_shape_quad(shape, vertex_point(vertex->cx, vertex->cy), point);
        return 0;
    default:
        return -1;
    }
}

static int feed_outline(struct msdf_glyph_job *job)
{
    int bounds[2] = { 0, -1 }, i;
    for (i = 0; i < job->vertex_count; i += 1) {
        if (i > bounds[1]) {
            bounds[0] = i;
            bounds[1] = contour_last(job->vertices, i, job->vertex_count);
        }
        if (feed_vertex(job, i, bounds)) {
            return -1;
        }
    }
    return 0;
}

int msdf_glyph_render(struct msdf_glyph_job *job, unsigned char *pixels, int stride)
{
    if (!job->box.inked) {
        return -1;
    }
    msdf_shape_reset(&job->shape, job->glyph_pixels / job->units_per_em, job->translation);
    if (feed_outline(job) || msdf_shape_finish(&job->shape)) {
        return -1;
    }
    job->tile.width = job->box.width;
    job->tile.height = job->box.height;
    job->tile.range = job->range;
    return msdf_generate(&job->shape, &job->tile, pixels, stride);
}
