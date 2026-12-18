#include <emscripten/emscripten.h>
#include <stdint.h>
#include <string.h>
#include <webgpu/webgpu.h>

#include "quad_scene.h"

enum { instance_stride = sizeof(QuadInstance), attribute_count = 5, binding_count = 3, strip_vertex_count = 4 };

static const char quad_shader_source[] = {
#embed "quad.wgsl"
};

typedef struct {
    WGPUInstance instance;
    WGPUAdapter adapter;
    WGPUDevice device;
    WGPUQueue queue;
    WGPUSurface surface;
    WGPURenderPipeline pipeline;
    WGPUBuffer viewport;
    WGPUBuffer instances;
    WGPUTexture atlas;
    WGPUSampler sampler;
    WGPUBindGroup bind_group;
    uint32_t instance_count;
} EmRenderer;

static EmRenderer renderer;
static QuadInstance scene_instances[scene_instance_capacity];
static uint8_t scene_atlas[scene_atlas_size * scene_atlas_size];

EM_JS(void, report_done, (int status), { if (globalThis['juiEmDone']) globalThis['juiEmDone'](status); });

static WGPUStringView text(const char *value) {
    WGPUStringView view = {value, WGPU_STRLEN};
    return view;
}

static void configure_surface(void) {
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvas = {
        .chain = {.sType = WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector},
        .selector = text("#screen"),
    };
    WGPUSurfaceDescriptor descriptor = {.nextInChain = &canvas.chain};
    renderer.surface = wgpuInstanceCreateSurface(renderer.instance, &descriptor);
    WGPUSurfaceConfiguration configuration = {
        .device = renderer.device,
        .format = WGPUTextureFormat_RGBA8Unorm,
        .usage = WGPUTextureUsage_RenderAttachment,
        .width = scene_width,
        .height = scene_height,
        .alphaMode = WGPUCompositeAlphaMode_Opaque,
        .presentMode = WGPUPresentMode_Fifo,
    };
    wgpuSurfaceConfigure(renderer.surface, &configuration);
}

static WGPUVertexBufferLayout instance_layout(void) {
    static const WGPUVertexAttribute attributes[attribute_count] = {
        {.format = WGPUVertexFormat_Float32x4, .offset = 0, .shaderLocation = 0},
        {.format = WGPUVertexFormat_Unorm8x4, .offset = 16, .shaderLocation = 1},
        {.format = WGPUVertexFormat_Unorm8x4, .offset = 20, .shaderLocation = 2},
        {.format = WGPUVertexFormat_Float32x4, .offset = 24, .shaderLocation = 3},
        {.format = WGPUVertexFormat_Float32x4, .offset = 40, .shaderLocation = 4},
    };
    WGPUVertexBufferLayout layout = {
        .stepMode = WGPUVertexStepMode_Instance,
        .arrayStride = instance_stride,
        .attributeCount = attribute_count,
        .attributes = attributes,
    };
    return layout;
}

static void create_pipeline(void) {
    WGPUShaderSourceWGSL source = {
        .chain = {.sType = WGPUSType_ShaderSourceWGSL},
        .code = {quad_shader_source, sizeof quad_shader_source},
    };
    WGPUShaderModuleDescriptor module_descriptor = {.nextInChain = &source.chain};
    WGPUShaderModule module = wgpuDeviceCreateShaderModule(renderer.device, &module_descriptor);
    WGPUBlendComponent premultiplied = {WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_OneMinusSrcAlpha};
    WGPUBlendState blend = {premultiplied, premultiplied};
    WGPUColorTargetState target = {
        .format = WGPUTextureFormat_RGBA8Unorm,
        .blend = &blend,
        .writeMask = WGPUColorWriteMask_All,
    };
    WGPUFragmentState fragment = {.module = module, .entryPoint = text("quad_fragment"), .targetCount = 1, .targets = &target};
    WGPUVertexBufferLayout layout = instance_layout();
    WGPURenderPipelineDescriptor descriptor = {
        .vertex = {.module = module, .entryPoint = text("quad_vertex"), .bufferCount = 1, .buffers = &layout},
        .primitive = {.topology = WGPUPrimitiveTopology_TriangleStrip},
        .multisample = {.count = 1, .mask = 0xffffffffu},
        .fragment = &fragment,
    };
    renderer.pipeline = wgpuDeviceCreateRenderPipeline(renderer.device, &descriptor);
    wgpuShaderModuleRelease(module);
}

static WGPUBuffer create_buffer(uint64_t size, WGPUBufferUsage usage, const void *contents) {
    WGPUBufferDescriptor descriptor = {.usage = usage | WGPUBufferUsage_CopyDst, .size = size};
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(renderer.device, &descriptor);
    wgpuQueueWriteBuffer(renderer.queue, buffer, 0, contents, size);
    return buffer;
}

static void create_atlas(void) {
    scene_build_atlas(scene_atlas);
    WGPUTextureDescriptor descriptor = {
        .usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst,
        .dimension = WGPUTextureDimension_2D,
        .size = {scene_atlas_size, scene_atlas_size, 1},
        .format = WGPUTextureFormat_R8Unorm,
        .mipLevelCount = 1,
        .sampleCount = 1,
    };
    renderer.atlas = wgpuDeviceCreateTexture(renderer.device, &descriptor);
    WGPUTexelCopyTextureInfo destination = {.texture = renderer.atlas, .aspect = WGPUTextureAspect_All};
    WGPUTexelCopyBufferLayout layout = {.bytesPerRow = scene_atlas_size, .rowsPerImage = scene_atlas_size};
    WGPUExtent3D extent = {scene_atlas_size, scene_atlas_size, 1};
    wgpuQueueWriteTexture(renderer.queue, &destination, scene_atlas, sizeof scene_atlas, &layout, &extent);
    WGPUSamplerDescriptor sampler = {
        .addressModeU = WGPUAddressMode_ClampToEdge,
        .addressModeV = WGPUAddressMode_ClampToEdge,
        .addressModeW = WGPUAddressMode_ClampToEdge,
        .magFilter = WGPUFilterMode_Nearest,
        .minFilter = WGPUFilterMode_Nearest,
        .mipmapFilter = WGPUMipmapFilterMode_Nearest,
        .lodMaxClamp = 32.0f,
        .maxAnisotropy = 1,
    };
    renderer.sampler = wgpuDeviceCreateSampler(renderer.device, &sampler);
}

static void create_bind_group(void) {
    WGPUBindGroupEntry entries[binding_count] = {
        {.binding = 0, .buffer = renderer.viewport, .size = sizeof(QuadViewport)},
        {.binding = 1, .textureView = wgpuTextureCreateView(renderer.atlas, NULL)},
        {.binding = 2, .sampler = renderer.sampler},
    };
    WGPUBindGroupDescriptor descriptor = {
        .layout = wgpuRenderPipelineGetBindGroupLayout(renderer.pipeline, 0),
        .entryCount = binding_count,
        .entries = entries,
    };
    renderer.bind_group = wgpuDeviceCreateBindGroup(renderer.device, &descriptor);
}

static void create_resources(void) {
    QuadViewport viewport = scene_viewport();
    renderer.viewport = create_buffer(sizeof viewport, WGPUBufferUsage_Uniform, &viewport);
    renderer.instance_count = scene_build_instances(scene_instances, scene_instance_capacity);
    renderer.instances = create_buffer(sizeof scene_instances, WGPUBufferUsage_Vertex, scene_instances);
    create_atlas();
    create_bind_group();
}

static WGPURenderPassColorAttachment clear_attachment(WGPUTextureView view) {
    WGPURenderPassColorAttachment attachment = {
        .view = view,
        .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
        .loadOp = WGPULoadOp_Clear,
        .storeOp = WGPUStoreOp_Store,
        .clearValue = {scene_clear_red / 255.0, scene_clear_green / 255.0, scene_clear_blue / 255.0, 1.0},
    };
    return attachment;
}

static void on_work_done(WGPUQueueWorkDoneStatus status, WGPUStringView message, void *first, void *second) {
    (void)message;
    (void)first;
    (void)second;
    report_done(status == WGPUQueueWorkDoneStatus_Success ? 0 : 1);
}

static void draw_frame(void) {
    WGPUSurfaceTexture surface_texture;
    wgpuSurfaceGetCurrentTexture(renderer.surface, &surface_texture);
    WGPUTextureView view = wgpuTextureCreateView(surface_texture.texture, NULL);
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(renderer.device, NULL);
    WGPURenderPassColorAttachment attachment = clear_attachment(view);
    WGPURenderPassDescriptor pass_descriptor = {.colorAttachmentCount = 1, .colorAttachments = &attachment};
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &pass_descriptor);
    wgpuRenderPassEncoderSetPipeline(pass, renderer.pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, renderer.bind_group, 0, NULL);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, renderer.instances, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDraw(pass, strip_vertex_count, renderer.instance_count, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, NULL);
    wgpuQueueSubmit(renderer.queue, 1, &commands);
    WGPUQueueWorkDoneCallbackInfo done = {.mode = WGPUCallbackMode_AllowSpontaneous, .callback = on_work_done};
    wgpuQueueOnSubmittedWorkDone(renderer.queue, done);
}

static void on_device(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void *first,
                      void *second) {
    (void)message;
    (void)first;
    (void)second;
    if (status != WGPURequestDeviceStatus_Success) {
        report_done(2);
        return;
    }
    renderer.device = device;
    renderer.queue = wgpuDeviceGetQueue(device);
    configure_surface();
    create_pipeline();
    create_resources();
    draw_frame();
}

static int adapter_is_swiftshader(WGPUAdapter adapter) {
    WGPUAdapterInfo info = {0};
    wgpuAdapterGetInfo(adapter, &info);
    const char *architecture = info.architecture.data;
    int matches = architecture != NULL && info.architecture.length == strlen("swiftshader") &&
                  memcmp(architecture, "swiftshader", info.architecture.length) == 0;
    wgpuAdapterInfoFreeMembers(info);
    return matches;
}

static void on_adapter(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void *first,
                       void *second) {
    (void)message;
    (void)first;
    (void)second;
    if (status != WGPURequestAdapterStatus_Success || !adapter_is_swiftshader(adapter)) {
        report_done(3);
        return;
    }
    renderer.adapter = adapter;
    WGPURequestDeviceCallbackInfo callback = {.mode = WGPUCallbackMode_AllowSpontaneous, .callback = on_device};
    wgpuAdapterRequestDevice(adapter, NULL, callback);
}

int main(void) {
    renderer.instance = wgpuCreateInstance(NULL);
    WGPURequestAdapterCallbackInfo callback = {.mode = WGPUCallbackMode_AllowSpontaneous, .callback = on_adapter};
    wgpuInstanceRequestAdapter(renderer.instance, NULL, callback);
    return 0;
}
