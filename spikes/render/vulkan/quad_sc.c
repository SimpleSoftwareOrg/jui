#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <vulkan/vulkan_sc.h>

#include "memory_probe.h"
#include "quad_scene.h"

enum {
    max_devices = 8,
    max_queue_families = 16,
    max_extensions = 512,
    bytes_per_pixel = 4,
    strip_vertex_count = 4,
    nanoseconds_per_millisecond = 1000000,
    max_faults = 16,
    command_pool_reserved_bytes = 1 << 16,
    host_buffer_count = 4,
    image_count = 2,
    descriptor_binding_count = 3
};

static const uint8_t pipeline_cache_bytes[] = {
#include "quad_cache.h"
};

static const uint8_t quad_pipeline_uuid[VK_UUID_SIZE] = {'J', 'U', 'I', '-', 'Q', 'U', 'A', 'D',
                                                         '-', 'P', 'I', 'P', 'E', '-', '0', '1'};

typedef struct {
    const char *device_filter;
    const char *crop_path;
    bool validate;
    bool linger;
} Options;

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    void *mapped;
} HostBuffer;

typedef struct {
    VkInstance instance;
    VkDebugUtilsMessengerEXT messenger;
    VkPhysicalDevice physical_device;
    VkPhysicalDeviceMemoryProperties memory_properties;
    bool has_memory_budget;
    uint32_t queue_family;
    VkDevice device;
    VkQueue queue;
    VkImage target_image;
    VkDeviceMemory target_memory;
    VkImageView target_view;
    VkRenderPass render_pass;
    VkFramebuffer framebuffer;
    VkPipelineCache pipeline_cache;
    VkDeviceSize pipeline_pool_entry_size;
    VkDescriptorSetLayout set_layout;
    VkPipelineLayout pipeline_layout;
    VkPipeline pipeline;
    HostBuffer viewport_buffer;
    HostBuffer instance_buffer;
    HostBuffer staging_buffer;
    HostBuffer readback_buffer;
    VkImage atlas_image;
    VkDeviceMemory atlas_memory;
    VkImageView atlas_view;
    VkSampler sampler;
    VkDescriptorPool descriptor_pool;
    VkDescriptorSet descriptor_set;
    VkCommandPool command_pool;
    VkCommandBuffer command_buffer;
    VkFence fence;
    uint32_t instance_count;
    uint64_t library_gpu_bytes;
} Renderer;

static Options options;
static Renderer renderer;
static uint32_t debug_message_count;
static QuadInstance scene_instances[scene_instance_capacity];
static uint8_t scene_atlas[scene_atlas_size * scene_atlas_size];
static struct timespec start_time;

static void fail(const char *what, VkResult result) {
    fprintf(stderr, "FAIL: %s (VkResult %d)\n", what, (int)result);
    exit(1);
}

static void check(VkResult result, const char *what) {
    if (result != VK_SUCCESS) fail(what, result);
}

static double elapsed_milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    int64_t nanoseconds = (int64_t)(now.tv_sec - start_time.tv_sec) * 1000000000 + (now.tv_nsec - start_time.tv_nsec);
    return (double)nanoseconds / nanoseconds_per_millisecond;
}

static uint64_t budget_used_kib(void) {
    if (renderer.physical_device == VK_NULL_HANDLE || !renderer.has_memory_budget) return 0;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2,
                                                    .pNext = &budget};
    vkGetPhysicalDeviceMemoryProperties2(renderer.physical_device, &properties);
    uint64_t used = 0;
    for (uint32_t heap = 0; heap < properties.memoryProperties.memoryHeapCount; heap++) used += budget.heapUsage[heap];
    return used / 1024;
}

static void probe(const char *step) {
    memory_probe_print(step, memory_probe_process(), budget_used_kib(), renderer.library_gpu_bytes);
    printf("time step=%s ms=%.2f\n", step, elapsed_milliseconds());
}

static VKAPI_ATTR VkBool32 VKAPI_CALL on_debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                       VkDebugUtilsMessageTypeFlagsEXT types,
                                                       const VkDebugUtilsMessengerCallbackDataEXT *data,
                                                       void *user_data) {
    (void)types;
    (void)user_data;
    debug_message_count++;
    const char *label = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "ERROR" : "WARN";
    fprintf(stderr, "[validation %s] %s\n", label, data->pMessage);
    return VK_FALSE;
}

static VkDebugUtilsMessengerCreateInfoEXT messenger_info(void) {
    VkDebugUtilsMessengerCreateInfoEXT info = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = on_debug_message,
    };
    return info;
}

static void create_validated_instance(VkApplicationInfo *application) {
    VkDebugUtilsMessengerCreateInfoEXT messenger = messenger_info();
    const char *layers[] = {"VK_LAYER_KHRONOS_validation"};
    const char *extensions[] = {VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
    VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = &messenger,
        .pApplicationInfo = application,
        .enabledLayerCount = 1,
        .ppEnabledLayerNames = layers,
        .enabledExtensionCount = 1,
        .ppEnabledExtensionNames = extensions,
    };
    check(vkCreateInstance(&info, NULL, &renderer.instance), "vkCreateInstance with validation");
    PFN_vkCreateDebugUtilsMessengerEXT create_messenger =
        (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(renderer.instance, "vkCreateDebugUtilsMessengerEXT");
    if (create_messenger == NULL) fail("vkCreateDebugUtilsMessengerEXT missing", VK_ERROR_EXTENSION_NOT_PRESENT);
    check(create_messenger(renderer.instance, &messenger, NULL, &renderer.messenger), "vkCreateDebugUtilsMessengerEXT");
}

static void create_instance(void) {
    VkApplicationInfo application = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "jui-quad-sc",
        .apiVersion = VKSC_API_VERSION_1_0,
    };
    if (options.validate) {
        create_validated_instance(&application);
        return;
    }
    VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &application};
    check(vkCreateInstance(&info, NULL, &renderer.instance), "vkCreateInstance");
}

static bool device_has_extension(VkPhysicalDevice physical_device, const char *name) {
    static VkExtensionProperties extensions[max_extensions];
    uint32_t count = max_extensions;
    vkEnumerateDeviceExtensionProperties(physical_device, NULL, &count, extensions);
    for (uint32_t index = 0; index < count; index++) {
        if (strcmp(extensions[index].extensionName, name) == 0) return true;
    }
    return false;
}

static uint32_t pick_queue_family(VkPhysicalDevice physical_device) {
    VkQueueFamilyProperties families[max_queue_families];
    uint32_t count = max_queue_families;
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &count, families);
    for (uint32_t index = 0; index < count; index++) {
        if (families[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) return index;
    }
    fail("no graphics queue family", VK_ERROR_FEATURE_NOT_PRESENT);
    return 0;
}

static bool device_allowed(const VkPhysicalDeviceProperties *properties) {
    if (strstr(properties->deviceName, options.device_filter) == NULL) return false;
    if (properties->deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) return true;
    const char *approval = getenv("JUI_REAL_GPU_APPROVED");
    return approval != NULL && strcmp(approval, "1") == 0;
}

static void select_physical_device(void) {
    VkPhysicalDevice devices[max_devices];
    uint32_t count = max_devices;
    check(vkEnumeratePhysicalDevices(renderer.instance, &count, devices), "vkEnumeratePhysicalDevices");
    for (uint32_t index = 0; index < count; index++) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(devices[index], &properties);
        printf("physical device %u: %s (type %d)\n", index, properties.deviceName, (int)properties.deviceType);
        if (renderer.physical_device == VK_NULL_HANDLE && device_allowed(&properties)) {
            renderer.physical_device = devices[index];
            printf("selected device: %s\n", properties.deviceName);
        }
    }
    if (renderer.physical_device == VK_NULL_HANDLE) {
        fprintf(stderr, "ABORT: no allowed device matches '%s'\n", options.device_filter);
        exit(2);
    }
    renderer.queue_family = pick_queue_family(renderer.physical_device);
    renderer.has_memory_budget = device_has_extension(renderer.physical_device, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    vkGetPhysicalDeviceMemoryProperties(renderer.physical_device, &renderer.memory_properties);
}

static void print_driver(void) {
    VkPhysicalDeviceDriverProperties driver = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
    vkGetPhysicalDeviceProperties2(renderer.physical_device, &properties);
    printf("driver: %s / %s, memory_budget=%d\n", driver.driverName, driver.driverInfo, renderer.has_memory_budget);
}

static VkDeviceSize pool_entry_size_for(const uint8_t uuid[VK_UUID_SIZE]) {
    VkPipelineCacheHeaderVersionSafetyCriticalOne header;
    memcpy(&header, pipeline_cache_bytes, sizeof header);
    for (uint32_t index = 0; index < header.pipelineIndexCount; index++) {
        VkPipelineCacheSafetyCriticalIndexEntry entry;
        size_t offset = (size_t)header.pipelineIndexOffset + (size_t)index * header.pipelineIndexStride;
        memcpy(&entry, pipeline_cache_bytes + offset, sizeof entry);
        if (memcmp(entry.pipelineIdentifier, uuid, VK_UUID_SIZE) == 0) return entry.pipelineMemorySize;
    }
    fail("pipeline identifier not in embedded pipeline cache", VK_ERROR_NO_PIPELINE_MATCH);
    return 0;
}

static VkPipelineCacheCreateInfo pipeline_cache_info(void) {
    VkPipelineCacheCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .flags = VK_PIPELINE_CACHE_CREATE_READ_ONLY_BIT | VK_PIPELINE_CACHE_CREATE_USE_APPLICATION_STORAGE_BIT,
        .initialDataSize = sizeof pipeline_cache_bytes,
        .pInitialData = pipeline_cache_bytes,
    };
    return info;
}

static VkDeviceObjectReservationCreateInfo object_reservation(const VkPipelineCacheCreateInfo *cache_info,
                                                              const VkPipelinePoolSize *pool_size) {
    VkDeviceObjectReservationCreateInfo reservation = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_OBJECT_RESERVATION_CREATE_INFO,
        .pipelineCacheCreateInfoCount = 1,
        .pPipelineCacheCreateInfos = cache_info,
        .pipelinePoolSizeCount = 1,
        .pPipelinePoolSizes = pool_size,
        .commandBufferRequestCount = 1,
        .fenceRequestCount = 1,
        .deviceMemoryRequestCount = host_buffer_count + image_count,
        .bufferRequestCount = host_buffer_count,
        .imageRequestCount = image_count,
        .imageViewRequestCount = image_count,
        .samplerRequestCount = 1,
        .pipelineCacheRequestCount = 1,
        .pipelineLayoutRequestCount = 1,
        .renderPassRequestCount = 1,
        .graphicsPipelineRequestCount = 1,
        .descriptorSetLayoutRequestCount = 1,
        .descriptorPoolRequestCount = 1,
        .descriptorSetRequestCount = 1,
        .framebufferRequestCount = 1,
        .commandPoolRequestCount = 1,
        .subpassDescriptionRequestCount = 1,
        .attachmentDescriptionRequestCount = 1,
        .descriptorSetLayoutBindingRequestCount = descriptor_binding_count,
        .descriptorSetLayoutBindingLimit = descriptor_binding_count,
        .maxImageViewMipLevels = 1,
        .maxImageViewArrayLayers = 1,
    };
    return reservation;
}

static void create_device(void) {
    select_physical_device();
    print_driver();
    renderer.pipeline_pool_entry_size = pool_entry_size_for(quad_pipeline_uuid);
    printf("pipeline pool entry size from cache: %llu\n", (unsigned long long)renderer.pipeline_pool_entry_size);
    VkPipelineCacheCreateInfo cache_info = pipeline_cache_info();
    VkPipelinePoolSize pool_size = {.sType = VK_STRUCTURE_TYPE_PIPELINE_POOL_SIZE,
                                    .poolEntrySize = renderer.pipeline_pool_entry_size,
                                    .poolEntryCount = 1};
    VkDeviceObjectReservationCreateInfo reservation = object_reservation(&cache_info, &pool_size);
    VkPhysicalDeviceVulkanSC10Features sc_features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_SC_1_0_FEATURES,
        .pNext = &reservation,
        .shaderAtomicInstructions = VK_FALSE,
    };
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = renderer.queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    const char *extensions[] = {VK_EXT_MEMORY_BUDGET_EXTENSION_NAME};
    VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &sc_features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue_info,
        .enabledExtensionCount = renderer.has_memory_budget ? 1 : 0,
        .ppEnabledExtensionNames = extensions,
    };
    check(vkCreateDevice(renderer.physical_device, &info, NULL, &renderer.device), "vkCreateDevice");
    vkGetDeviceQueue(renderer.device, renderer.queue_family, 0, &renderer.queue);
    VkPipelineCacheCreateInfo runtime_cache_info = pipeline_cache_info();
    check(vkCreatePipelineCache(renderer.device, &runtime_cache_info, NULL, &renderer.pipeline_cache),
          "vkCreatePipelineCache");
}

static uint32_t find_memory_type(uint32_t allowed_types, VkMemoryPropertyFlags wanted) {
    for (uint32_t index = 0; index < renderer.memory_properties.memoryTypeCount; index++) {
        bool allowed = (allowed_types & (1u << index)) != 0;
        bool matches = (renderer.memory_properties.memoryTypes[index].propertyFlags & wanted) == wanted;
        if (allowed && matches) return index;
    }
    fail("no suitable memory type", VK_ERROR_OUT_OF_DEVICE_MEMORY);
    return 0;
}

static VkDeviceMemory allocate_memory(VkMemoryRequirements requirements, VkMemoryPropertyFlags wanted) {
    VkMemoryAllocateInfo info = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = requirements.size,
        .memoryTypeIndex = find_memory_type(requirements.memoryTypeBits, wanted),
    };
    VkDeviceMemory memory;
    check(vkAllocateMemory(renderer.device, &info, NULL, &memory), "vkAllocateMemory");
    renderer.library_gpu_bytes += requirements.size;
    return memory;
}

static HostBuffer create_host_buffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    HostBuffer host = {0};
    VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    check(vkCreateBuffer(renderer.device, &info, NULL, &host.buffer), "vkCreateBuffer");
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(renderer.device, host.buffer, &requirements);
    host.memory = allocate_memory(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    check(vkBindBufferMemory(renderer.device, host.buffer, host.memory, 0), "vkBindBufferMemory");
    check(vkMapMemory(renderer.device, host.memory, 0, VK_WHOLE_SIZE, 0, &host.mapped), "vkMapMemory");
    return host;
}

static void destroy_host_buffer(HostBuffer *host) {
    vkUnmapMemory(renderer.device, host->memory);
    vkDestroyBuffer(renderer.device, host->buffer, NULL);
}

static VkImage create_image(VkFormat format, uint32_t width, uint32_t height, VkImageUsageFlags usage,
                            VkDeviceMemory *memory) {
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {width, height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    VkImage image;
    check(vkCreateImage(renderer.device, &info, NULL, &image), "vkCreateImage");
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(renderer.device, image, &requirements);
    *memory = allocate_memory(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkBindImageMemory(renderer.device, image, *memory, 0), "vkBindImageMemory");
    return image;
}

static VkImageView create_view(VkImage image, VkFormat format) {
    VkImageViewCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    VkImageView view;
    check(vkCreateImageView(renderer.device, &info, NULL, &view), "vkCreateImageView");
    return view;
}

static void create_render_pass(void) {
    VkAttachmentDescription attachment = {
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
    };
    VkAttachmentReference color_reference = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_reference,
    };
    VkSubpassDependency dependencies[2] = {
        {.srcSubpass = VK_SUBPASS_EXTERNAL,
         .dstSubpass = 0,
         .srcStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
         .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
         .srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
         .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT},
        {.srcSubpass = 0,
         .dstSubpass = VK_SUBPASS_EXTERNAL,
         .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
         .dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
         .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
         .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT},
    };
    VkRenderPassCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &attachment,
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 2,
        .pDependencies = dependencies,
    };
    check(vkCreateRenderPass(renderer.device, &info, NULL, &renderer.render_pass), "vkCreateRenderPass");
}

static void create_target(void) {
    renderer.target_image =
        create_image(VK_FORMAT_R8G8B8A8_UNORM, scene_width, scene_height,
                     VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, &renderer.target_memory);
    renderer.target_view = create_view(renderer.target_image, VK_FORMAT_R8G8B8A8_UNORM);
    create_render_pass();
    VkFramebufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = renderer.render_pass,
        .attachmentCount = 1,
        .pAttachments = &renderer.target_view,
        .width = scene_width,
        .height = scene_height,
        .layers = 1,
    };
    check(vkCreateFramebuffer(renderer.device, &info, NULL, &renderer.framebuffer), "vkCreateFramebuffer");
}

static void create_set_layout(void) {
    VkDescriptorSetLayoutBinding bindings[3] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
    };
    VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 3,
        .pBindings = bindings,
    };
    check(vkCreateDescriptorSetLayout(renderer.device, &set_info, NULL, &renderer.set_layout), "vkCreateDescriptorSetLayout");
    VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &renderer.set_layout,
    };
    check(vkCreatePipelineLayout(renderer.device, &layout_info, NULL, &renderer.pipeline_layout), "vkCreatePipelineLayout");
}

static VkPipelineVertexInputStateCreateInfo instance_input(void) {
    static const VkVertexInputBindingDescription binding = {0, sizeof(QuadInstance), VK_VERTEX_INPUT_RATE_INSTANCE};
    static const VkVertexInputAttributeDescription attributes[5] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadInstance, rect)},
        {1, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(QuadInstance, fill)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(QuadInstance, edge)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadInstance, shape)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadInstance, atlas_rect)},
    };
    VkPipelineVertexInputStateCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &binding,
        .vertexAttributeDescriptionCount = 5,
        .pVertexAttributeDescriptions = attributes,
    };
    return info;
}

static VkPipelineColorBlendAttachmentState premultiplied_blend(void) {
    VkPipelineColorBlendAttachmentState blend = {
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                          VK_COLOR_COMPONENT_A_BIT,
    };
    return blend;
}

static void create_graphics_pipeline(void) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = VK_NULL_HANDLE, .pName = "quad_vertex"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = VK_NULL_HANDLE, .pName = "quad_fragment"},
    };
    VkPipelineVertexInputStateCreateInfo vertex_input = instance_input();
    VkPipelineInputAssemblyStateCreateInfo input_assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
    };
    VkViewport viewport = {0.0f, 0.0f, (float)scene_width, (float)scene_height, 0.0f, 1.0f};
    VkRect2D scissor = {{0, 0}, {scene_width, scene_height}};
    VkPipelineViewportStateCreateInfo viewport_state = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .pViewports = &viewport,
        .scissorCount = 1,
        .pScissors = &scissor,
    };
    VkPipelineRasterizationStateCreateInfo rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo multisample = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    VkPipelineColorBlendAttachmentState blend = premultiplied_blend();
    VkPipelineColorBlendStateCreateInfo color_blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &blend,
    };
    VkPipelineOfflineCreateInfo offline = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_OFFLINE_CREATE_INFO,
        .matchControl = VK_PIPELINE_MATCH_CONTROL_APPLICATION_UUID_EXACT_MATCH,
        .poolEntrySize = renderer.pipeline_pool_entry_size,
    };
    memcpy(offline.pipelineIdentifier, quad_pipeline_uuid, VK_UUID_SIZE);
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &offline,
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport_state,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pColorBlendState = &color_blend,
        .layout = renderer.pipeline_layout,
        .renderPass = renderer.render_pass,
    };
    check(vkCreateGraphicsPipelines(renderer.device, renderer.pipeline_cache, 1, &info, NULL, &renderer.pipeline),
          "vkCreateGraphicsPipelines");
}

static void create_pipeline(void) {
    create_set_layout();
    create_graphics_pipeline();
}

static void create_sampler(void) {
    VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_NEAREST,
        .minFilter = VK_FILTER_NEAREST,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .maxLod = 0.0f,
    };
    check(vkCreateSampler(renderer.device, &info, NULL, &renderer.sampler), "vkCreateSampler");
}

static void create_descriptor_set(void) {
    VkDescriptorPoolSize sizes[3] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1},
        {VK_DESCRIPTOR_TYPE_SAMPLER, 1},
    };
    VkDescriptorPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = 3,
        .pPoolSizes = sizes,
    };
    check(vkCreateDescriptorPool(renderer.device, &pool_info, NULL, &renderer.descriptor_pool), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo allocate_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = renderer.descriptor_pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &renderer.set_layout,
    };
    check(vkAllocateDescriptorSets(renderer.device, &allocate_info, &renderer.descriptor_set), "vkAllocateDescriptorSets");
}

static void write_descriptor_set(void) {
    VkDescriptorBufferInfo buffer_info = {renderer.viewport_buffer.buffer, 0, sizeof(QuadViewport)};
    VkDescriptorImageInfo image_info = {VK_NULL_HANDLE, renderer.atlas_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo sampler_info = {renderer.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
    VkWriteDescriptorSet writes[3] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = renderer.descriptor_set, .dstBinding = 0,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &buffer_info},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = renderer.descriptor_set, .dstBinding = 1,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &image_info},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = renderer.descriptor_set, .dstBinding = 2,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler_info},
    };
    vkUpdateDescriptorSets(renderer.device, 3, writes, 0, NULL);
}

static void fill_host_buffers(void) {
    QuadViewport viewport = scene_viewport();
    memcpy(renderer.viewport_buffer.mapped, &viewport, sizeof viewport);
    renderer.instance_count = scene_build_instances(scene_instances, scene_instance_capacity);
    memcpy(renderer.instance_buffer.mapped, scene_instances, sizeof scene_instances);
    scene_build_atlas(scene_atlas);
    memcpy(renderer.staging_buffer.mapped, scene_atlas, sizeof scene_atlas);
}

static void create_commands(void) {
    VkCommandPoolMemoryReservationCreateInfo reservation = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_MEMORY_RESERVATION_CREATE_INFO,
        .commandPoolReservedSize = command_pool_reserved_bytes,
        .commandPoolMaxCommandBuffers = 1,
    };
    VkCommandPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .pNext = &reservation,
        .queueFamilyIndex = renderer.queue_family,
    };
    check(vkCreateCommandPool(renderer.device, &pool_info, NULL, &renderer.command_pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocate_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = renderer.command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    check(vkAllocateCommandBuffers(renderer.device, &allocate_info, &renderer.command_buffer), "vkAllocateCommandBuffers");
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    check(vkCreateFence(renderer.device, &fence_info, NULL, &renderer.fence), "vkCreateFence");
}

static void create_resources(void) {
    renderer.viewport_buffer = create_host_buffer(sizeof(QuadViewport), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    renderer.instance_buffer = create_host_buffer(sizeof scene_instances, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    renderer.staging_buffer = create_host_buffer(sizeof scene_atlas, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    renderer.readback_buffer = create_host_buffer((VkDeviceSize)scene_crop_width * scene_crop_height * bytes_per_pixel,
                                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    renderer.atlas_image = create_image(VK_FORMAT_R8_UNORM, scene_atlas_size, scene_atlas_size,
                                        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, &renderer.atlas_memory);
    renderer.atlas_view = create_view(renderer.atlas_image, VK_FORMAT_R8_UNORM);
    create_sampler();
    create_descriptor_set();
    write_descriptor_set();
    fill_host_buffers();
    create_commands();
}

static void atlas_barrier(VkCommandBuffer commands, VkImageLayout from, VkImageLayout to, VkAccessFlags source_access,
                          VkAccessFlags destination_access, VkPipelineStageFlags source_stage,
                          VkPipelineStageFlags destination_stage) {
    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = source_access,
        .dstAccessMask = destination_access,
        .oldLayout = from,
        .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = renderer.atlas_image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    vkCmdPipelineBarrier(commands, source_stage, destination_stage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

static void record_atlas_upload(VkCommandBuffer commands) {
    atlas_barrier(commands, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                  VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy region = {
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {scene_atlas_size, scene_atlas_size, 1},
    };
    vkCmdCopyBufferToImage(commands, renderer.staging_buffer.buffer, renderer.atlas_image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    atlas_barrier(commands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                  VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
}

static void record_draw(VkCommandBuffer commands) {
    VkClearValue clear = {.color = {.float32 = {scene_clear_red / 255.0f, scene_clear_green / 255.0f,
                                                scene_clear_blue / 255.0f, 1.0f}}};
    VkRenderPassBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = renderer.render_pass,
        .framebuffer = renderer.framebuffer,
        .renderArea = {{0, 0}, {scene_width, scene_height}},
        .clearValueCount = 1,
        .pClearValues = &clear,
    };
    VkDeviceSize offset = 0;
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.pipeline);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer.pipeline_layout, 0, 1,
                            &renderer.descriptor_set, 0, NULL);
    vkCmdBindVertexBuffers(commands, 0, 1, &renderer.instance_buffer.buffer, &offset);
    vkCmdDraw(commands, strip_vertex_count, renderer.instance_count, 0, 0);
    vkCmdEndRenderPass(commands);
}

static void record_readback(VkCommandBuffer commands) {
    VkBufferImageCopy region = {
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {scene_crop_width, scene_crop_height, 1},
    };
    vkCmdCopyImageToBuffer(commands, renderer.target_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           renderer.readback_buffer.buffer, 1, &region);
    VkMemoryBarrier to_host = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
    };
    vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &to_host, 0, NULL, 0,
                         NULL);
}

static void draw_first_frame(void) {
    VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    check(vkBeginCommandBuffer(renderer.command_buffer, &begin), "vkBeginCommandBuffer");
    record_atlas_upload(renderer.command_buffer);
    record_draw(renderer.command_buffer);
    record_readback(renderer.command_buffer);
    check(vkEndCommandBuffer(renderer.command_buffer), "vkEndCommandBuffer");
    VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &renderer.command_buffer,
    };
    check(vkQueueSubmit(renderer.queue, 1, &submit, renderer.fence), "vkQueueSubmit");
    check(vkWaitForFences(renderer.device, 1, &renderer.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences");
}

static bool verify_crop(void) {
    const uint8_t *rgba = renderer.readback_buffer.mapped;
    uint32_t stride = scene_crop_width * bytes_per_pixel;
    uint32_t failures = scene_check_crop(rgba, stride);
    printf("pixels: %u/%u checks pass, crop digest %016llx\n", scene_pixel_check_count() - failures,
           scene_pixel_check_count(), (unsigned long long)scene_crop_digest(rgba, stride));
    if (options.crop_path == NULL) return failures == 0;
    FILE *file = fopen(options.crop_path, "wb");
    if (file == NULL) return false;
    size_t written = fwrite(rgba, 1, (size_t)stride * scene_crop_height, file);
    fclose(file);
    return failures == 0 && written == (size_t)stride * scene_crop_height;
}

static void report_faults(void) {
    VkFaultData faults[max_faults];
    for (uint32_t index = 0; index < max_faults; index++) faults[index] = (VkFaultData){.sType = VK_STRUCTURE_TYPE_FAULT_DATA};
    uint32_t count = max_faults;
    VkBool32 unrecorded = VK_FALSE;
    VkResult result =
        vkGetFaultData(renderer.device, VK_FAULT_QUERY_BEHAVIOR_GET_AND_CLEAR_ALL_FAULTS, &unrecorded, &count, faults);
    printf("vkGetFaultData: result=%d faults=%u unrecorded=%u\n", (int)result, count, unrecorded);
}

static void report_command_memory(void) {
    VkCommandPoolMemoryConsumption consumption = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_MEMORY_CONSUMPTION};
    vkGetCommandPoolMemoryConsumption(renderer.device, renderer.command_pool, renderer.command_buffer, &consumption);
    printf("command buffer memory: %llu bytes (pool reserved %d)\n",
           (unsigned long long)consumption.commandBufferAllocated, command_pool_reserved_bytes);
}

static void destroy_all(void) {
    VkDevice device = renderer.device;
    vkDestroyFence(device, renderer.fence, NULL);
    vkDestroySampler(device, renderer.sampler, NULL);
    vkDestroyImageView(device, renderer.atlas_view, NULL);
    vkDestroyImage(device, renderer.atlas_image, NULL);
    destroy_host_buffer(&renderer.readback_buffer);
    destroy_host_buffer(&renderer.staging_buffer);
    destroy_host_buffer(&renderer.instance_buffer);
    destroy_host_buffer(&renderer.viewport_buffer);
    vkDestroyPipeline(device, renderer.pipeline, NULL);
    vkDestroyPipelineLayout(device, renderer.pipeline_layout, NULL);
    vkDestroyDescriptorSetLayout(device, renderer.set_layout, NULL);
    vkDestroyFramebuffer(device, renderer.framebuffer, NULL);
    vkDestroyRenderPass(device, renderer.render_pass, NULL);
    vkDestroyImageView(device, renderer.target_view, NULL);
    vkDestroyImage(device, renderer.target_image, NULL);
    vkDestroyPipelineCache(device, renderer.pipeline_cache, NULL);
    vkDestroyDevice(device, NULL);
}

static void destroy_instance(void) {
    if (renderer.messenger != VK_NULL_HANDLE) {
        PFN_vkDestroyDebugUtilsMessengerEXT destroy_messenger =
            (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(renderer.instance, "vkDestroyDebugUtilsMessengerEXT");
        destroy_messenger(renderer.instance, renderer.messenger, NULL);
    }
    vkDestroyInstance(renderer.instance, NULL);
}

static void linger(void) {
    printf("lingering pid=%d\n", (int)getpid());
    fflush(stdout);
    struct timespec pause = {.tv_sec = 2, .tv_nsec = 0};
    nanosleep(&pause, NULL);
}

static void parse_options(int argc, char **argv) {
    for (int index = 1; index < argc; index++) {
        if (strcmp(argv[index], "--validate") == 0) options.validate = true;
        if (strcmp(argv[index], "--linger") == 0) options.linger = true;
        if (strcmp(argv[index], "--device") == 0 && index + 1 < argc) options.device_filter = argv[++index];
        else if (strcmp(argv[index], "--crop") == 0 && index + 1 < argc) options.crop_path = argv[++index];
    }
    if (options.device_filter == NULL) {
        fprintf(stderr, "usage: quad_sc --device <name substring> [--crop out.rgba] [--validate]\n");
        exit(2);
    }
}

int main(int argc, char **argv) {
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    parse_options(argc, argv);
    probe("start");
    create_instance();
    printf("validation layer mapped: %s\n", memory_probe_has_mapping("khronos_validation") ? "yes" : "no");
    probe("instance");
    create_device();
    probe("device");
    create_target();
    probe("target");
    create_pipeline();
    probe("pipeline");
    create_resources();
    probe("resources");
    draw_first_frame();
    probe("first_draw");
    bool pixels_ok = verify_crop();
    if (options.linger) linger();
    report_command_memory();
    report_faults();
    destroy_all();
    destroy_instance();
    printf("validation messages: %u\n", debug_message_count);
    bool passed = pixels_ok && debug_message_count == 0;
    printf("%s total_ms=%.2f\n", passed ? "PASS" : "FAIL", elapsed_milliseconds());
    return passed ? 0 : 1;
}
