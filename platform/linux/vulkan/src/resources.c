#include <string.h>

#include "internal.h"

static const VkFormat target_format = VK_FORMAT_R8G8B8A8_UNORM;
static const VkFormat atlas_format = VK_FORMAT_R8G8B8A8_UNORM;
enum { viewport_floats = 4 };

static bool create_buffer(struct vulkan_buffer *host, VkDeviceSize size, VkBufferUsageFlags usage) {
    VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    if (!vulkan_check(vkCreateBuffer(vulkan.device, &info, NULL, &host->buffer), "vkCreateBuffer")) {
        return false;
    }
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(vulkan.device, host->buffer, &requirements);
    host->memory = vulkan_allocate(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    host->size = size;
    return host->memory != VK_NULL_HANDLE && vulkan_check(vkBindBufferMemory(vulkan.device, host->buffer, host->memory, 0), "vkBindBufferMemory") &&
           vulkan_check(vkMapMemory(vulkan.device, host->memory, 0, VK_WHOLE_SIZE, 0, &host->mapped), "vkMapMemory");
}

static bool create_view(struct vulkan_image *image, VkFormat format) {
    VkImageViewCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    return vulkan_check(vkCreateImageView(vulkan.device, &info, NULL, &image->view), "vkCreateImageView");
}

static bool create_image(struct vulkan_image *image, VkFormat format, VkExtent3D extent, VkImageUsageFlags usage) {
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = extent,
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (!vulkan_check(vkCreateImage(vulkan.device, &info, NULL, &image->image), "vkCreateImage")) {
        return false;
    }
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(vulkan.device, image->image, &requirements);
    image->memory = vulkan_allocate(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    return image->memory != VK_NULL_HANDLE && vulkan_check(vkBindImageMemory(vulkan.device, image->image, image->memory, 0), "vkBindImageMemory") &&
           create_view(image, format);
}

static bool create_render_pass(void) {
    VkAttachmentDescription attachment = {
        .format = target_format,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
    };
    VkAttachmentReference colour = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &colour};
    VkSubpassDependency dependencies[] = {
        {VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_TRANSFER_READ_BIT,
         VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0},
        {0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
         VK_ACCESS_TRANSFER_READ_BIT, 0},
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
    return vulkan_check(vkCreateRenderPass(vulkan.device, &info, NULL, &vulkan.render_pass), "vkCreateRenderPass");
}

static bool create_target(void) {
    VkExtent3D extent = {vulkan.target_width, vulkan.target_height, 1};
    if (!create_image(&vulkan.target, target_format, extent, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) {
        return false;
    }
    VkFramebufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = vulkan.render_pass,
        .attachmentCount = 1,
        .pAttachments = &vulkan.target.view,
        .width = vulkan.target_width,
        .height = vulkan.target_height,
        .layers = 1,
    };
    return vulkan_check(vkCreateFramebuffer(vulkan.device, &info, NULL, &vulkan.framebuffer), "vkCreateFramebuffer");
}

static bool create_sampler(void) {
    VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .maxLod = 0.0f,
    };
    return vulkan_check(vkCreateSampler(vulkan.device, &info, NULL, &vulkan.sampler), "vkCreateSampler");
}

static bool create_set_layout(void) {
    VkDescriptorSetLayoutBinding bindings[vulkan_binding_count] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
    };
    VkDescriptorSetLayoutCreateInfo set_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = vulkan_binding_count, .pBindings = bindings};
    if (!vulkan_check(vkCreateDescriptorSetLayout(vulkan.device, &set_info, NULL, &vulkan.set_layout), "vkCreateDescriptorSetLayout")) {
        return false;
    }
    VkPipelineLayoutCreateInfo layout_info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &vulkan.set_layout};
    return vulkan_check(vkCreatePipelineLayout(vulkan.device, &layout_info, NULL, &vulkan.pipeline_layout), "vkCreatePipelineLayout");
}

static bool create_descriptor_set(void) {
    VkDescriptorPoolSize sizes[vulkan_binding_count] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}, {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1}, {VK_DESCRIPTOR_TYPE_SAMPLER, 1}};
    VkDescriptorPoolCreateInfo pool_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = vulkan_binding_count, .pPoolSizes = sizes};
    if (!vulkan_check(vkCreateDescriptorPool(vulkan.device, &pool_info, NULL, &vulkan.descriptor_pool), "vkCreateDescriptorPool")) {
        return false;
    }
    VkDescriptorSetAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = vulkan.descriptor_pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &vulkan.set_layout,
    };
    return vulkan_check(vkAllocateDescriptorSets(vulkan.device, &allocate, &vulkan.descriptor_set), "vkAllocateDescriptorSets");
}

static void write_descriptor_set(void) {
    VkDescriptorBufferInfo buffer = {vulkan.viewport.buffer, 0, vulkan.viewport.size};
    VkDescriptorImageInfo image = {VK_NULL_HANDLE, vulkan.atlas.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo sampler = {vulkan.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
    VkWriteDescriptorSet writes[vulkan_binding_count] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vulkan.descriptor_set, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &buffer},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vulkan.descriptor_set, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &image},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vulkan.descriptor_set, .dstBinding = 2, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler},
    };
    vkUpdateDescriptorSets(vulkan.device, vulkan_binding_count, writes, 0, NULL);
}

static bool create_commands(void) {
    VkCommandPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = vulkan.queue_family,
    };
    if (!vulkan_variant_command_pool(&pool_info) || !vulkan_check(vkCreateCommandPool(vulkan.device, &pool_info, NULL, &vulkan.command_pool), "vkCreateCommandPool")) {
        return false;
    }
    VkCommandBufferAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = vulkan.command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    return vulkan_check(vkAllocateCommandBuffers(vulkan.device, &allocate, &vulkan.commands), "vkAllocateCommandBuffers") &&
           vulkan_check(vkCreateFence(vulkan.device, &fence, NULL, &vulkan.fence), "vkCreateFence");
}

static void write_viewport(void) {
    float viewport[] = {(float)vulkan.config.width, (float)vulkan.config.height, 1.0f / (float)vulkan.config.width, 1.0f / (float)vulkan.config.height};
    memcpy(vulkan.viewport.mapped, viewport, sizeof viewport);
}

static bool create_sized(void) {
    VkDeviceSize pixels = (VkDeviceSize)vulkan.target_width * vulkan.target_height * vulkan_texel_bytes;
    bool created = create_target() && create_buffer(&vulkan.readback, pixels, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (created) {
        write_viewport();
    }
    return created;
}

static bool create_buffers(void) {
    VkDeviceSize instances = (VkDeviceSize)vulkan.config.instance_capacity * sizeof(struct render_instance);
    return create_buffer(&vulkan.viewport, (VkDeviceSize)(sizeof(float) * viewport_floats), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) &&
           create_buffer(&vulkan.instances, instances, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) &&
           create_buffer(&vulkan.staging, vulkan_staging_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
}

bool vulkan_start_resources(void) {
    vulkan.target_width = vulkan.config.width;
    vulkan.target_height = vulkan.config.height;
    VkExtent3D atlas = {vulkan.config.atlas_size, vulkan.config.atlas_size, 1};
    return create_render_pass() && create_buffers() && create_sized() &&
           create_image(&vulkan.atlas, atlas_format, atlas, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT) && create_sampler() &&
           create_set_layout() && create_descriptor_set() && (write_descriptor_set(), true) && create_commands();
}

#ifdef JUI_VULKAN_SC
static const bool renderer_frees_memory = false;
#else
static const bool renderer_frees_memory = true;
#endif

static void destroy_buffer(struct vulkan_buffer *host) {
    vkDestroyBuffer(vulkan.device, host->buffer, NULL);
    if (renderer_frees_memory && host->mapped != NULL) {
        vkUnmapMemory(vulkan.device, host->memory);
    }
#ifndef JUI_VULKAN_SC
    vkFreeMemory(vulkan.device, host->memory, NULL);
#endif
}

static void destroy_image(struct vulkan_image *image) {
    vkDestroyImageView(vulkan.device, image->view, NULL);
    vkDestroyImage(vulkan.device, image->image, NULL);
#ifndef JUI_VULKAN_SC
    vkFreeMemory(vulkan.device, image->memory, NULL);
#endif
}

static void destroy_sized(void) {
    destroy_buffer(&vulkan.readback);
    vkDestroyFramebuffer(vulkan.device, vulkan.framebuffer, NULL);
    destroy_image(&vulkan.target);
    vulkan.readback = (struct vulkan_buffer){0};
    vulkan.target = (struct vulkan_image){0};
    vulkan.framebuffer = VK_NULL_HANDLE;
}

static uint32_t wider(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static bool regrow(uint32_t width, uint32_t height) {
    if (!renderer_frees_memory || !vulkan_check(vkDeviceWaitIdle(vulkan.device), "vkDeviceWaitIdle")) {
        return false;
    }
    destroy_sized();
    vulkan.target_width = wider(vulkan.target_width, width);
    vulkan.target_height = wider(vulkan.target_height, height);
    vulkan.failed = !create_sized();
    return !vulkan.failed;
}

bool vulkan_renderer_resize(uint32_t width, uint32_t height) {
    if (vulkan.failed || vulkan.device == VK_NULL_HANDLE || width == 0 || height == 0) {
        return false;
    }
    bool fits = width <= vulkan.target_width && height <= vulkan.target_height;
    if (!fits && !regrow(width, height)) {
        return false;
    }
    vulkan.config.width = width;
    vulkan.config.height = height;
    write_viewport();
    return true;
}

void vulkan_stop_resources(void) {
    vkDestroyFence(vulkan.device, vulkan.fence, NULL);
    vkDestroySampler(vulkan.device, vulkan.sampler, NULL);
    destroy_image(&vulkan.atlas);
    destroy_sized();
    destroy_buffer(&vulkan.staging);
    destroy_buffer(&vulkan.instances);
    destroy_buffer(&vulkan.viewport);
    vkDestroyPipeline(vulkan.device, vulkan.pipeline, NULL);
    vkDestroyPipelineLayout(vulkan.device, vulkan.pipeline_layout, NULL);
    vkDestroyDescriptorSetLayout(vulkan.device, vulkan.set_layout, NULL);
    vkDestroyRenderPass(vulkan.device, vulkan.render_pass, NULL);
}
