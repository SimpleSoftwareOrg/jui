#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan_sc.h>

enum {
    image_width = 256,
    image_height = 256,
    pattern_count = 4096,
    workgroup_size = 64,
    max_devices = 8,
    max_queue_families = 16,
    max_faults = 16,
    command_pool_reserved_bytes = 1 << 20
};

static const uint8_t pipeline_cache_bytes[] = {
#include "pipeline_cache.h"
};

static const uint8_t compute_pipeline_uuid[VK_UUID_SIZE] = {'S', 'C', 'H', 'E', 'L', 'L', 'O', '-',
                                                            'C', 'O', 'M', 'P', 'U', 'T', 'E', '1'};
static const uint8_t graphics_pipeline_uuid[VK_UUID_SIZE] = {'S', 'C', 'H', 'E', 'L', 'L', 'O', '-',
                                                             'T', 'R', 'I', 'A', 'N', 'G', 'L', 'E'};

typedef struct {
    VkInstance instance;
    VkDebugUtilsMessengerEXT messenger;
    VkPhysicalDevice physical_device;
    VkPhysicalDeviceMemoryProperties memory_properties;
    uint32_t queue_family;
    VkDevice device;
    VkQueue queue;
    VkDeviceSize compute_pool_entry_size;
    VkDeviceSize graphics_pool_entry_size;
    VkPipelineCache pipeline_cache;
    VkDescriptorSetLayout compute_set_layout;
    VkPipelineLayout compute_layout;
    VkPipeline compute_pipeline;
    VkDescriptorPool descriptor_pool;
    VkDescriptorSet descriptor_set;
    VkBuffer pattern_buffer;
    VkDeviceMemory pattern_memory;
    VkImage color_image;
    VkDeviceMemory color_memory;
    VkImageView color_view;
    VkRenderPass render_pass;
    VkFramebuffer framebuffer;
    VkPipelineLayout graphics_layout;
    VkPipeline graphics_pipeline;
    VkBuffer readback_buffer;
    VkDeviceMemory readback_memory;
    VkCommandPool command_pool;
    VkCommandBuffer command_buffer;
    VkFence fence;
} App;

static App app;
static uint32_t validation_error_count;
static uint8_t image_pixels[image_width * image_height * 3];

static void fail(const char *what, VkResult result) {
    fprintf(stderr, "FAIL: %s (VkResult %d)\n", what, (int)result);
    exit(1);
}

static void check(VkResult result, const char *what) {
    if (result != VK_SUCCESS) fail(what, result);
}

static VKAPI_ATTR VkBool32 VKAPI_CALL on_debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                       VkDebugUtilsMessageTypeFlagsEXT types,
                                                       const VkDebugUtilsMessengerCallbackDataEXT *data,
                                                       void *user_data) {
    (void)types;
    (void)user_data;
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) validation_error_count++;
    const char *label = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "ERROR" : "WARN";
    fprintf(stderr, "[debug-utils %s] %s\n", label, data->pMessage);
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

static void create_instance(void) {
    VkApplicationInfo application = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "hello_sc",
        .apiVersion = VKSC_API_VERSION_1_0,
    };
    VkDebugUtilsMessengerCreateInfoEXT messenger = messenger_info();
    const char *extensions[] = {VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
    VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = &messenger,
        .pApplicationInfo = &application,
        .enabledExtensionCount = 1,
        .ppEnabledExtensionNames = extensions,
    };
    check(vkCreateInstance(&info, NULL, &app.instance), "vkCreateInstance");
    PFN_vkCreateDebugUtilsMessengerEXT create_messenger =
        (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(app.instance, "vkCreateDebugUtilsMessengerEXT");
    if (create_messenger == NULL) fail("vkCreateDebugUtilsMessengerEXT missing", VK_ERROR_EXTENSION_NOT_PRESENT);
    check(create_messenger(app.instance, &messenger, NULL, &app.messenger), "vkCreateDebugUtilsMessengerEXT");
}

static uint32_t pick_queue_family(VkPhysicalDevice physical_device) {
    VkQueueFamilyProperties families[max_queue_families];
    uint32_t count = max_queue_families;
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &count, families);
    VkQueueFlags wanted = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
    for (uint32_t index = 0; index < count; index++) {
        if ((families[index].queueFlags & wanted) == wanted) return index;
    }
    fail("no graphics+compute queue family", VK_ERROR_FEATURE_NOT_PRESENT);
    return 0;
}

static void pick_physical_device(void) {
    VkPhysicalDevice devices[max_devices];
    uint32_t count = max_devices;
    check(vkEnumeratePhysicalDevices(app.instance, &count, devices), "vkEnumeratePhysicalDevices");
    if (count == 0) fail("no Vulkan SC physical device", VK_ERROR_INITIALIZATION_FAILED);
    VkPhysicalDeviceVulkanSC10Properties sc_properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_SC_1_0_PROPERTIES};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &sc_properties};
    vkGetPhysicalDeviceProperties2(devices[0], &properties);
    printf("physical device: %s (driver api %u.%u.%u)\n", properties.properties.deviceName,
           VK_API_VERSION_MAJOR(properties.properties.apiVersion), VK_API_VERSION_MINOR(properties.properties.apiVersion),
           VK_API_VERSION_PATCH(properties.properties.apiVersion));
    if (strstr(properties.properties.deviceName, "llvmpipe") == NULL) {
        fprintf(stderr, "ABORT: device is not llvmpipe, refusing to run\n");
        exit(2);
    }
    printf("sc properties: maxRenderPassSubpasses=%u maxCommandBufferSize=%llu recyclePipelineMemory=%u\n",
           sc_properties.maxRenderPassSubpasses, (unsigned long long)sc_properties.maxCommandBufferSize,
           sc_properties.recyclePipelineMemory);
    app.physical_device = devices[0];
    app.queue_family = pick_queue_family(devices[0]);
    vkGetPhysicalDeviceMemoryProperties(devices[0], &app.memory_properties);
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

static void create_device(void) {
    app.compute_pool_entry_size = pool_entry_size_for(compute_pipeline_uuid);
    app.graphics_pool_entry_size = pool_entry_size_for(graphics_pipeline_uuid);
    printf("pipeline pool entry sizes from cache: compute=%llu graphics=%llu\n",
           (unsigned long long)app.compute_pool_entry_size, (unsigned long long)app.graphics_pool_entry_size);
    VkPipelineCacheCreateInfo cache_info = pipeline_cache_info();
    VkPipelinePoolSize pool_sizes[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_POOL_SIZE, .poolEntrySize = app.compute_pool_entry_size, .poolEntryCount = 1},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_POOL_SIZE, .poolEntrySize = app.graphics_pool_entry_size, .poolEntryCount = 1},
    };
    VkDeviceObjectReservationCreateInfo reservation = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_OBJECT_RESERVATION_CREATE_INFO,
        .pipelineCacheCreateInfoCount = 1,
        .pPipelineCacheCreateInfos = &cache_info,
        .pipelinePoolSizeCount = 2,
        .pPipelinePoolSizes = pool_sizes,
        .commandBufferRequestCount = 1,
        .fenceRequestCount = 1,
        .deviceMemoryRequestCount = 3,
        .bufferRequestCount = 2,
        .imageRequestCount = 1,
        .imageViewRequestCount = 1,
        .pipelineCacheRequestCount = 1,
        .pipelineLayoutRequestCount = 2,
        .renderPassRequestCount = 1,
        .graphicsPipelineRequestCount = 1,
        .computePipelineRequestCount = 1,
        .descriptorSetLayoutRequestCount = 1,
        .descriptorPoolRequestCount = 1,
        .descriptorSetRequestCount = 1,
        .framebufferRequestCount = 1,
        .commandPoolRequestCount = 1,
        .subpassDescriptionRequestCount = 1,
        .attachmentDescriptionRequestCount = 1,
        .descriptorSetLayoutBindingRequestCount = 1,
        .descriptorSetLayoutBindingLimit = 1,
        .maxImageViewMipLevels = 1,
        .maxImageViewArrayLayers = 1,
    };
    VkPhysicalDeviceVulkanSC10Features sc_features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_SC_1_0_FEATURES,
        .pNext = &reservation,
        .shaderAtomicInstructions = VK_FALSE,
    };
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = app.queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &sc_features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue_info,
    };
    check(vkCreateDevice(app.physical_device, &info, NULL, &app.device), "vkCreateDevice");
    vkGetDeviceQueue(app.device, app.queue_family, 0, &app.queue);
    VkPipelineCacheCreateInfo runtime_cache_info = pipeline_cache_info();
    check(vkCreatePipelineCache(app.device, &runtime_cache_info, NULL, &app.pipeline_cache), "vkCreatePipelineCache");
}

static uint32_t find_memory_type(uint32_t allowed_types, VkMemoryPropertyFlags wanted) {
    for (uint32_t index = 0; index < app.memory_properties.memoryTypeCount; index++) {
        bool allowed = (allowed_types & (1u << index)) != 0;
        bool matches = (app.memory_properties.memoryTypes[index].propertyFlags & wanted) == wanted;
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
    check(vkAllocateMemory(app.device, &info, NULL, &memory), "vkAllocateMemory");
    return memory;
}

static void create_host_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkBuffer *buffer, VkDeviceMemory *memory) {
    VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    check(vkCreateBuffer(app.device, &info, NULL, buffer), "vkCreateBuffer");
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(app.device, *buffer, &requirements);
    *memory = allocate_memory(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    check(vkBindBufferMemory(app.device, *buffer, *memory, 0), "vkBindBufferMemory");
}

static VkPipelineOfflineCreateInfo offline_info(const uint8_t uuid[VK_UUID_SIZE], VkDeviceSize pool_entry_size) {
    VkPipelineOfflineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_OFFLINE_CREATE_INFO,
        .matchControl = VK_PIPELINE_MATCH_CONTROL_APPLICATION_UUID_EXACT_MATCH,
        .poolEntrySize = pool_entry_size,
    };
    memcpy(info.pipelineIdentifier, uuid, VK_UUID_SIZE);
    return info;
}

static void create_compute_layout(void) {
    VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    };
    VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1,
        .pBindings = &binding,
    };
    check(vkCreateDescriptorSetLayout(app.device, &set_info, NULL, &app.compute_set_layout), "vkCreateDescriptorSetLayout");
    VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &app.compute_set_layout,
    };
    check(vkCreatePipelineLayout(app.device, &layout_info, NULL, &app.compute_layout), "vkCreatePipelineLayout compute");
}

static void create_compute_pipeline(void) {
    VkPipelineOfflineCreateInfo offline = offline_info(compute_pipeline_uuid, app.compute_pool_entry_size);
    VkComputePipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .pNext = &offline,
        .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = VK_NULL_HANDLE,
            .pName = "main",
        },
        .layout = app.compute_layout,
    };
    check(vkCreateComputePipelines(app.device, app.pipeline_cache, 1, &info, NULL, &app.compute_pipeline),
          "vkCreateComputePipelines");
}

static void create_compute_descriptors(void) {
    create_host_buffer(pattern_count * sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &app.pattern_buffer,
                       &app.pattern_memory);
    VkDescriptorPoolSize pool_size = {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1};
    VkDescriptorPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = 1,
        .pPoolSizes = &pool_size,
    };
    check(vkCreateDescriptorPool(app.device, &pool_info, NULL, &app.descriptor_pool), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo allocate_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = app.descriptor_pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &app.compute_set_layout,
    };
    check(vkAllocateDescriptorSets(app.device, &allocate_info, &app.descriptor_set), "vkAllocateDescriptorSets");
    VkDescriptorBufferInfo buffer_info = {.buffer = app.pattern_buffer, .range = VK_WHOLE_SIZE};
    VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = app.descriptor_set,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pBufferInfo = &buffer_info,
    };
    vkUpdateDescriptorSets(app.device, 1, &write, 0, NULL);
}

static void create_color_target(void) {
    VkImageCreateInfo image_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = {image_width, image_height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    check(vkCreateImage(app.device, &image_info, NULL, &app.color_image), "vkCreateImage");
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(app.device, app.color_image, &requirements);
    app.color_memory = allocate_memory(requirements, 0);
    check(vkBindImageMemory(app.device, app.color_image, app.color_memory, 0), "vkBindImageMemory");
    VkImageViewCreateInfo view_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = app.color_image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    check(vkCreateImageView(app.device, &view_info, NULL, &app.color_view), "vkCreateImageView");
    create_host_buffer((VkDeviceSize)image_width * image_height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                       &app.readback_buffer, &app.readback_memory);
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
    VkSubpassDependency to_transfer = {
        .srcSubpass = 0,
        .dstSubpass = VK_SUBPASS_EXTERNAL,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
    };
    VkRenderPassCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &attachment,
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &to_transfer,
    };
    check(vkCreateRenderPass(app.device, &info, NULL, &app.render_pass), "vkCreateRenderPass");
    VkFramebufferCreateInfo framebuffer_info = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = app.render_pass,
        .attachmentCount = 1,
        .pAttachments = &app.color_view,
        .width = image_width,
        .height = image_height,
        .layers = 1,
    };
    check(vkCreateFramebuffer(app.device, &framebuffer_info, NULL, &app.framebuffer), "vkCreateFramebuffer");
}

static void create_graphics_pipeline(void) {
    VkPipelineLayoutCreateInfo layout_info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    check(vkCreatePipelineLayout(app.device, &layout_info, NULL, &app.graphics_layout), "vkCreatePipelineLayout graphics");
    VkPipelineShaderStageCreateInfo stages[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .pName = "main"},
    };
    VkPipelineVertexInputStateCreateInfo vertex_input = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo input_assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkViewport viewport = {0.0f, 0.0f, (float)image_width, (float)image_height, 0.0f, 1.0f};
    VkRect2D scissor = {{0, 0}, {image_width, image_height}};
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
    VkPipelineColorBlendAttachmentState blend_attachment = {
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                          VK_COLOR_COMPONENT_A_BIT,
    };
    VkPipelineColorBlendStateCreateInfo color_blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOp = VK_LOGIC_OP_CLEAR,
        .attachmentCount = 1,
        .pAttachments = &blend_attachment,
    };
    VkPipelineOfflineCreateInfo offline = offline_info(graphics_pipeline_uuid, app.graphics_pool_entry_size);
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
        .layout = app.graphics_layout,
        .renderPass = app.render_pass,
        .subpass = 0,
    };
    check(vkCreateGraphicsPipelines(app.device, app.pipeline_cache, 1, &info, NULL, &app.graphics_pipeline),
          "vkCreateGraphicsPipelines");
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
        .queueFamilyIndex = app.queue_family,
    };
    check(vkCreateCommandPool(app.device, &pool_info, NULL, &app.command_pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocate_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = app.command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    check(vkAllocateCommandBuffers(app.device, &allocate_info, &app.command_buffer), "vkAllocateCommandBuffers");
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    check(vkCreateFence(app.device, &fence_info, NULL, &app.fence), "vkCreateFence");
}

static void record_compute(VkCommandBuffer commands) {
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, app.compute_pipeline);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, app.compute_layout, 0, 1, &app.descriptor_set, 0, NULL);
    vkCmdDispatch(commands, pattern_count / workgroup_size, 1, 1);
}

static void record_draw(VkCommandBuffer commands) {
    VkClearValue clear = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 1.0f}}};
    VkRenderPassBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = app.render_pass,
        .framebuffer = app.framebuffer,
        .renderArea = {{0, 0}, {image_width, image_height}},
        .clearValueCount = 1,
        .pClearValues = &clear,
    };
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, app.graphics_pipeline);
    vkCmdDraw(commands, 3, 1, 0, 0);
    vkCmdEndRenderPass(commands);
}

static void record_readback(VkCommandBuffer commands) {
    VkBufferImageCopy region = {
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {image_width, image_height, 1},
    };
    vkCmdCopyImageToBuffer(commands, app.color_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, app.readback_buffer, 1, &region);
    VkMemoryBarrier to_host = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
    };
    vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &to_host, 0, NULL, 0, NULL);
}

static void record_and_submit(void) {
    VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    check(vkBeginCommandBuffer(app.command_buffer, &begin), "vkBeginCommandBuffer");
    record_compute(app.command_buffer);
    record_draw(app.command_buffer);
    record_readback(app.command_buffer);
    check(vkEndCommandBuffer(app.command_buffer), "vkEndCommandBuffer");
    VkCommandPoolMemoryConsumption consumption = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_MEMORY_CONSUMPTION};
    vkGetCommandPoolMemoryConsumption(app.device, app.command_pool, app.command_buffer, &consumption);
    printf("command buffer memory: %llu bytes (pool reserved %d)\n",
           (unsigned long long)consumption.commandBufferAllocated, command_pool_reserved_bytes);
    VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &app.command_buffer,
    };
    check(vkQueueSubmit(app.queue, 1, &submit, app.fence), "vkQueueSubmit");
    check(vkWaitForFences(app.device, 1, &app.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences");
}

static bool verify_pattern(void) {
    void *mapped;
    check(vkMapMemory(app.device, app.pattern_memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory pattern");
    const uint32_t *values = mapped;
    uint32_t mismatches = 0;
    for (uint32_t index = 0; index < pattern_count; index++) {
        uint32_t expected = (index * 2654435761u) ^ 0xA5A5A5A5u;
        if (values[index] != expected) mismatches++;
    }
    printf("compute: %u/%u words match, data[0..3] = %08x %08x %08x %08x\n", pattern_count - mismatches, pattern_count,
           values[0], values[1], values[2], values[3]);
    vkUnmapMemory(app.device, app.pattern_memory);
    return mismatches == 0;
}

static bool write_image(const char *path) {
    void *mapped;
    check(vkMapMemory(app.device, app.readback_memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory readback");
    const uint8_t *rgba = mapped;
    for (uint32_t pixel = 0; pixel < image_width * image_height; pixel++) {
        memcpy(&image_pixels[pixel * 3], &rgba[pixel * 4], 3);
    }
    uint32_t center = (image_height / 2 * image_width + image_width / 2) * 4;
    printf("graphics: pixel(0,0)=%u,%u,%u center=%u,%u,%u\n", rgba[0], rgba[1], rgba[2], rgba[center], rgba[center + 1],
           rgba[center + 2]);
    bool covered = rgba[3] == 255 && rgba[center + 3] == 255 && rgba[center] > 100;
    vkUnmapMemory(app.device, app.readback_memory);
    FILE *file = fopen(path, "wb");
    if (file == NULL) return false;
    fprintf(file, "P6\n%d %d\n255\n", image_width, image_height);
    size_t written = fwrite(image_pixels, 1, sizeof image_pixels, file);
    fclose(file);
    printf("wrote %s\n", path);
    return covered && written == sizeof image_pixels;
}

static void report_faults(void) {
    VkFaultData faults[max_faults];
    for (uint32_t index = 0; index < max_faults; index++) {
        faults[index] = (VkFaultData){.sType = VK_STRUCTURE_TYPE_FAULT_DATA};
    }
    uint32_t count = max_faults;
    VkBool32 unrecorded = VK_FALSE;
    VkResult result = vkGetFaultData(app.device, VK_FAULT_QUERY_BEHAVIOR_GET_AND_CLEAR_ALL_FAULTS, &unrecorded, &count, faults);
    printf("vkGetFaultData: result=%d faults=%u unrecorded=%u\n", (int)result, count, unrecorded);
    for (uint32_t index = 0; index < count; index++) {
        printf("  fault %u: level=%d type=%d\n", index, (int)faults[index].faultLevel, (int)faults[index].faultType);
    }
}

static void destroy_all(void) {
    vkDestroyFence(app.device, app.fence, NULL);
    vkDestroyPipeline(app.device, app.graphics_pipeline, NULL);
    vkDestroyPipeline(app.device, app.compute_pipeline, NULL);
    vkDestroyPipelineLayout(app.device, app.graphics_layout, NULL);
    vkDestroyPipelineLayout(app.device, app.compute_layout, NULL);
    vkDestroyFramebuffer(app.device, app.framebuffer, NULL);
    vkDestroyRenderPass(app.device, app.render_pass, NULL);
    vkDestroyImageView(app.device, app.color_view, NULL);
    vkDestroyImage(app.device, app.color_image, NULL);
    vkDestroyBuffer(app.device, app.readback_buffer, NULL);
    vkDestroyBuffer(app.device, app.pattern_buffer, NULL);
    vkDestroyDescriptorSetLayout(app.device, app.compute_set_layout, NULL);
    vkDestroyPipelineCache(app.device, app.pipeline_cache, NULL);
    vkDestroyDevice(app.device, NULL);
    PFN_vkDestroyDebugUtilsMessengerEXT destroy_messenger =
        (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(app.instance, "vkDestroyDebugUtilsMessengerEXT");
    if (destroy_messenger != NULL) destroy_messenger(app.instance, app.messenger, NULL);
    vkDestroyInstance(app.instance, NULL);
}

int main(int argc, char **argv) {
    const char *image_path = argc > 1 ? argv[1] : "hello_sc.ppm";
    create_instance();
    pick_physical_device();
    create_device();
    create_compute_layout();
    create_compute_pipeline();
    create_compute_descriptors();
    create_color_target();
    create_render_pass();
    create_graphics_pipeline();
    create_commands();
    record_and_submit();
    bool pattern_ok = verify_pattern();
    bool image_ok = write_image(image_path);
    report_faults();
    destroy_all();
    printf("validation errors: %u\n", validation_error_count);
    bool ok = pattern_ok && image_ok && validation_error_count == 0;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
