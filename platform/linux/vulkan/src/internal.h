#ifndef JUI_PLATFORM_LINUX_VULKAN_INTERNAL_H
#define JUI_PLATFORM_LINUX_VULKAN_INTERNAL_H

#ifdef JUI_VULKAN_SC
#include <vulkan/vulkan_sc.h>
#else
#include <vulkan/vulkan.h>
#endif

#include "vulkan_renderer.h"

enum vulkan_limits {
    vulkan_device_limit = 8,
    vulkan_family_limit = 16,
    vulkan_upload_limit = 64,
    vulkan_binding_count = 3,
    vulkan_attribute_count = 7,
    vulkan_buffer_count = 4,
    vulkan_image_count = 2,
    vulkan_strip_vertices = 4,
    vulkan_texel_bytes = 4,
    vulkan_staging_bytes = 32768
};

struct vulkan_buffer {
    VkBuffer buffer;
    VkDeviceMemory memory;
    void *mapped;
    VkDeviceSize size;
};

struct vulkan_image {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
};

struct vulkan_state {
    struct vulkan_renderer_config config;
    VkInstance instance;
    VkDebugUtilsMessengerEXT messenger;
    VkPhysicalDevice physical;
    VkPhysicalDeviceMemoryProperties memory_properties;
    uint32_t queue_family;
    VkDevice device;
    VkQueue queue;
    VkRenderPass render_pass;
    struct vulkan_image target;
    VkFramebuffer framebuffer;
    VkDescriptorSetLayout set_layout;
    VkPipelineLayout pipeline_layout;
    VkPipelineCache pipeline_cache;
    VkShaderModule shader;
    VkPipeline pipeline;
    struct vulkan_buffer viewport;
    struct vulkan_buffer instances;
    struct vulkan_buffer staging;
    struct vulkan_buffer readback;
    struct vulkan_image atlas;
    VkSampler sampler;
    VkDescriptorPool descriptor_pool;
    VkDescriptorSet descriptor_set;
    VkCommandPool command_pool;
    VkCommandBuffer commands;
    VkFence fence;
    VkBufferImageCopy uploads[vulkan_upload_limit];
    uint32_t upload_count;
    VkDeviceSize staging_used;
    uint32_t target_width;
    uint32_t target_height;
    bool atlas_ready;
    bool failed;
    struct vulkan_renderer_report report;
};

extern struct vulkan_state vulkan;

bool vulkan_check(VkResult result, const char *what);
bool vulkan_start_instance(void);
bool vulkan_start_device(void);
bool vulkan_start_resources(void);
bool vulkan_start_pipeline(void);
uint32_t vulkan_variant_api_version(void);
const void *vulkan_variant_device_chain(void);
bool vulkan_variant_command_pool(VkCommandPoolCreateInfo *info);
bool vulkan_variant_pipeline(VkGraphicsPipelineCreateInfo *info, VkPipelineShaderStageCreateInfo *stages);
void vulkan_variant_stop(void);
void vulkan_stop_resources(void);
VkDeviceMemory vulkan_allocate(VkMemoryRequirements requirements, VkMemoryPropertyFlags wanted);

bool vulkan_flush_uploads(void);
bool vulkan_area_fits(const struct render_area *area);

#endif
