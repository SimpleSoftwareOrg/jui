#include <stdint.h>

#include "quad_scene.h"

static const char quad_shader_source[] = {
#embed "quad.wgsl"
};

__attribute__((import_module("jui_gpu"), import_name("create_pipeline"))) void gpu_create_pipeline(const char *source,
                                                                                                    uint32_t length);
__attribute__((import_module("jui_gpu"), import_name("write_atlas"))) void gpu_write_atlas(const uint8_t *texels,
                                                                                            uint32_t width,
                                                                                            uint32_t height);
__attribute__((import_module("jui_gpu"), import_name("write_viewport"))) void gpu_write_viewport(
    const QuadViewport *viewport);
__attribute__((import_module("jui_gpu"), import_name("draw_quads"))) void gpu_draw_quads(const QuadInstance *instances,
                                                                                          uint32_t count,
                                                                                          uint32_t clear_rgba);

static QuadInstance scene_instances[scene_instance_capacity];
static uint8_t scene_atlas[scene_atlas_size * scene_atlas_size];

static uint32_t clear_colour(void) {
    return (uint32_t)scene_clear_red | (uint32_t)scene_clear_green << 8 | (uint32_t)scene_clear_blue << 16 | 0xffu << 24;
}

__attribute__((export_name("jui_start"))) uint32_t jui_start(void) {
    gpu_create_pipeline(quad_shader_source, sizeof quad_shader_source);
    scene_build_atlas(scene_atlas);
    gpu_write_atlas(scene_atlas, scene_atlas_size, scene_atlas_size);
    QuadViewport viewport = scene_viewport();
    gpu_write_viewport(&viewport);
    uint32_t count = scene_build_instances(scene_instances, scene_instance_capacity);
    gpu_draw_quads(scene_instances, count, clear_colour());
    return count;
}

__attribute__((export_name("jui_frame"))) uint32_t jui_frame(void) {
    uint32_t count = scene_build_instances(scene_instances, scene_instance_capacity);
    gpu_draw_quads(scene_instances, count, clear_colour());
    return count;
}
