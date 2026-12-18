#include <stdint.h>

#include "records.h"

enum {
    canvas_width = 640,
    canvas_height = 400,
    default_grid_columns = 16,
    grid_cell_height = 25,
    quad_inset = 2,
    quad_radius = 4,
    atlas_size = 8,
    inbox_capacity = 65536,
    outbox_capacity = 4096,
    component_absent = 0
};

enum : uint32_t {
    accept_failed = 0x80000000u,
    edge_colour = 0xff303030u,
    clear_colour = 0xff181010u
};

typedef struct {
    float rect[4];
    uint32_t fill;
    uint32_t edge;
    float shape[4];
    float atlas_rect[4];
} QuadInstance;

typedef struct {
    float size[2];
    float inverse_size[2];
} QuadViewport;

static const char quad_shader_source[] = {
#embed "quad.wgsl"
};

static const uint32_t type_colours[record_type_cap] = {
    0xff808080u, 0xff3c8ce6u, 0xff50b450u, 0xffe6a03cu, 0xffb45ab4u, 0xff3cc8c8u, 0xffc8c83cu, 0xff6464dcu,
    0xffdc6464u, 0xff64dc64u, 0xff9696f0u, 0xfff09696u, 0xff96f096u, 0xffc0c0c0u, 0xff404080u, 0xff804040u,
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

static _Alignas(8) uint8_t render_inbox[inbox_capacity];
static _Alignas(8) uint8_t render_outbox[outbox_capacity];
static uint8_t component_types[record_component_cap];
static QuadInstance render_instances[record_component_cap];
static uint8_t render_atlas[atlas_size * atlas_size];
static uint32_t outbox_length;
static uint32_t grid_columns = default_grid_columns;
static uint32_t scene_dirty;
static uint32_t last_commit;
static uint32_t action_sequence;
static uint32_t instance_count;

static void apply_surface(const SurfaceRecord *record) {
    grid_columns = record->columns;
    for (uint32_t index = 0; index < record_component_cap; index++) {
        component_types[index] = component_absent;
    }
}

static void apply_component(const ComponentRecord *record) {
    component_types[record->component] = (uint8_t)(record->type + 1);
}

static void apply_commit(const CommitRecord *record) {
    last_commit = record->header.sequence;
    scene_dirty = 1;
}

static uint32_t cell_width(void) {
    return canvas_width / grid_columns;
}

static uint32_t component_at(int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= canvas_width || y >= canvas_height) {
        return record_component_cap;
    }
    uint32_t index = (uint32_t)y / grid_cell_height * grid_columns + (uint32_t)x / cell_width();
    return index < record_component_cap && component_types[index] != component_absent ? index : record_component_cap;
}

static void emit_action(uint32_t component, uint32_t input_sequence) {
    ActionRecord record = {record_header(record_kind_action, ++action_sequence, input_sequence), 0, component,
                           input_sequence, 0};
    outbox_length = record_append(render_outbox, outbox_length, outbox_capacity, &record);
}

static void apply_input(const InputRecord *record) {
    if (record->action != record_input_pointer_down) {
        return;
    }
    uint32_t component = component_at(record->x, record->y);
    if (component < record_component_cap) {
        emit_action(component, record->header.sequence);
    }
}

static void apply_record(const RecordHeader *header) {
    switch (header->kind) {
    case record_kind_surface:
        apply_surface((const SurfaceRecord *)header);
        break;
    case record_kind_component:
        apply_component((const ComponentRecord *)header);
        break;
    case record_kind_commit:
        apply_commit((const CommitRecord *)header);
        break;
    case record_kind_input:
        apply_input((const InputRecord *)header);
        break;
    default:
        break;
    }
}

static QuadInstance quad_for(uint32_t index) {
    float width = (float)cell_width();
    float left = (float)(index % grid_columns) * width + quad_inset;
    float top = (float)(index / grid_columns * grid_cell_height) + quad_inset;
    QuadInstance quad = {{left, top, width - 2 * quad_inset, grid_cell_height - 2 * quad_inset},
                         type_colours[component_types[index] - 1],
                         edge_colour,
                         {quad_radius, 1, 0, 0},
                         {0, 0, 0, 0}};
    return quad;
}

static uint32_t build_instances(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < record_component_cap; index++) {
        if (component_types[index] != component_absent) {
            render_instances[count++] = quad_for(index);
        }
    }
    return count;
}

__attribute__((export_name("render_start"))) void render_start(void) {
    gpu_create_pipeline(quad_shader_source, sizeof quad_shader_source);
    gpu_write_atlas(render_atlas, atlas_size, atlas_size);
    QuadViewport viewport = {{canvas_width, canvas_height}, {1.0f / canvas_width, 1.0f / canvas_height}};
    gpu_write_viewport(&viewport);
}

__attribute__((export_name("render_accept"))) uint32_t render_accept(uint32_t length) {
    if (length > inbox_capacity) {
        return accept_failed;
    }
    uint32_t offset = 0;
    uint32_t accepted = 0;
    while (offset < length) {
        uint32_t size = record_check(render_inbox + offset, length - offset);
        if (size == record_invalid) {
            return accepted | accept_failed;
        }
        apply_record((const RecordHeader *)(render_inbox + offset));
        offset += size;
        accepted++;
    }
    return accepted;
}

__attribute__((export_name("render_frame"))) uint32_t render_frame(void) {
    if (!scene_dirty) {
        return 0;
    }
    scene_dirty = 0;
    instance_count = build_instances();
    gpu_draw_quads(render_instances, instance_count, clear_colour);
    return 1;
}

__attribute__((export_name("render_inbox_address"))) uint8_t *render_inbox_address(void) {
    return render_inbox;
}

__attribute__((export_name("render_inbox_capacity"))) uint32_t render_inbox_capacity(void) {
    return inbox_capacity;
}

__attribute__((export_name("render_outbox_address"))) uint8_t *render_outbox_address(void) {
    return render_outbox;
}

__attribute__((export_name("render_outbox_take"))) uint32_t render_outbox_take(void) {
    uint32_t length = outbox_length;
    outbox_length = 0;
    return length;
}

__attribute__((export_name("render_instances_address"))) QuadInstance *render_instances_address(void) {
    return render_instances;
}

__attribute__((export_name("render_instance_count"))) uint32_t render_instance_count(void) {
    return instance_count;
}

__attribute__((export_name("render_last_commit"))) uint32_t render_last_commit(void) {
    return last_commit;
}
