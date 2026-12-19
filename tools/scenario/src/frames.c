#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/draw/cpu.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    frame_repeats = 5,
    frame_magic = 0x4655494au,
    frame_version = 1,
    frame_path_room = 4096,
    nanoseconds_per_microsecond = 1000,
    microseconds_per_second = 1000000
};

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t width;
    uint32_t height;
    uint32_t atlas_side;
    uint32_t texel_bytes;
    uint32_t batches;
    uint32_t frame_microseconds;
} FrameHeader;

typedef struct {
    uint32_t count;
    uint32_t first;
} BatchHeader;

static char frame_path[frame_path_room];

bool runner_frames_wanted(void) {
    return getenv("JUI_FRAMES") != NULL;
}

static uint64_t clock_microseconds(void) {
    struct timespec moment;
    (void)timespec_get(&moment, TIME_UTC);
    return (uint64_t)moment.tv_sec * microseconds_per_second + (uint64_t)moment.tv_nsec / nanoseconds_per_microsecond;
}

static uint32_t median(uint32_t *spans) {
    for (uint32_t index = 1; index < frame_repeats; index++) {
        for (uint32_t place = index; place > 0 && spans[place - 1] > spans[place]; place--) {
            uint32_t held = spans[place];
            spans[place] = spans[place - 1];
            spans[place - 1] = held;
        }
    }
    return spans[frame_repeats / 2];
}

static uint32_t frame_time(JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows) {
    uint32_t spans[frame_repeats];
    for (uint32_t run = 0; run < frame_repeats; run++) {
        uint64_t start = clock_microseconds();
        (void)jui_draw_cpu_raster(drawing, engine, rows);
        spans[run] = (uint32_t)(clock_microseconds() - start);
    }
    return median(spans);
}

static bool write_batches(FILE *file, JuiDrawing *drawing, const JuiEngine *engine, uint32_t batches) {
    bool done = true;
    for (uint32_t batch = 0; batch < batches && done; batch++) {
        done = jui_draw_batch(drawing, engine, batch);
        BatchHeader header = {drawing->list.count, drawing->list.first};
        done = done && fwrite(&header, sizeof header, 1, file) == 1;
        done = done && fwrite(drawing->list.items, sizeof *drawing->list.items, header.count, file) == header.count;
    }
    return done;
}

static bool write_frame(FILE *file, JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows) {
    struct render_atlas atlas = jui_draw_cpu_view();
    uint32_t span = frame_time(drawing, engine, rows);
    FrameHeader header = {frame_magic, frame_version, rows->width, rows->count, atlas.width, text_atlas_texel_bytes, jui_draw_batches(drawing), span};
    size_t texels = (size_t)atlas.width * atlas.height * text_atlas_texel_bytes;
    size_t pixels = (size_t)rows->width * rows->count * raster_pixel_bytes;
    bool done = fwrite(&header, sizeof header, 1, file) == 1 && write_batches(file, drawing, engine, header.batches);
    done = done && fwrite(atlas.texels, 1, texels, file) == texels;
    return done && fwrite(rows->pixels, 1, pixels, file) == pixels;
}

bool runner_frame_write(JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows, const char *image_path) {
    size_t length = strlen(image_path);
    if (length < strlen(".ppm") || length + sizeof ".frame" > sizeof frame_path) {
        return false;
    }
    memcpy(frame_path, image_path, length - strlen(".ppm"));
    memcpy(frame_path + length - strlen(".ppm"), ".frame", sizeof ".frame");
    FILE *file = fopen(frame_path, "wb");
    bool done = file != 0 && write_frame(file, drawing, engine, rows);
    return file != 0 && fclose(file) == 0 && done;
}
