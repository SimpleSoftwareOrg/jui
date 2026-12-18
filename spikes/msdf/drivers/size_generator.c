#include "msdf.h"

enum { vertex_fields = 5, move_type = 1, line_type = 2 };

static struct msdf_shape generator_shape;
static struct msdf_tile generator_tile;

static struct msdf_point field_point(const short *fields, int offset)
{
    struct msdf_point point;
    point.horizontal = fields[offset];
    point.vertical = fields[offset + 1];
    return point;
}

static void feed(const short *fields)
{
    if (fields[0] == move_type) {
        msdf_shape_move(&generator_shape, field_point(fields, 1));
    } else if (fields[0] == line_type) {
        msdf_shape_line(&generator_shape, field_point(fields, 1));
    } else {
        msdf_shape_quad(&generator_shape, field_point(fields, 3), field_point(fields, 1));
    }
}

int jui_text_run(const unsigned char *input, int count, int packed_size, unsigned char *output)
{
    const short *fields = (const short *)input;
    const double *settings = (const double *)(input + count * vertex_fields * (int)sizeof(short));
    struct msdf_point translation;
    int i;
    translation.horizontal = settings[1];
    translation.vertical = settings[2];
    msdf_shape_reset(&generator_shape, settings[0], translation);
    for (i = 0; i < count; i += 1) {
        feed(fields + i * vertex_fields);
    }
    if (msdf_shape_finish(&generator_shape)) {
        return -1;
    }
    generator_tile.width = packed_size & 0xFFFF;
    generator_tile.height = packed_size >> 16;
    generator_tile.range = settings[3];
    return msdf_generate(&generator_shape, &generator_tile, output, generator_tile.width * 3);
}
