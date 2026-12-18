#include <stdio.h>

#include "internal.h"
#include "quad_spirv.h"

uint32_t vulkan_variant_api_version(void) {
    return VK_API_VERSION_1_2;
}

const void *vulkan_variant_device_chain(void) {
    return NULL;
}

bool vulkan_variant_command_pool(VkCommandPoolCreateInfo *info) {
    (void)info;
    return true;
}

bool vulkan_variant_pipeline(VkGraphicsPipelineCreateInfo *info, VkPipelineShaderStageCreateInfo *stages) {
    VkShaderModuleCreateInfo module = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof quad_spirv, .pCode = quad_spirv};
    if (!vulkan_check(vkCreateShaderModule(vulkan.device, &module, NULL, &vulkan.shader), "vkCreateShaderModule")) {
        return false;
    }
    stages[0].module = vulkan.shader;
    stages[1].module = vulkan.shader;
    info->basePipelineIndex = -1;
    return vulkan_check(vkCreateGraphicsPipelines(vulkan.device, VK_NULL_HANDLE, 1, info, NULL, &vulkan.pipeline), "vkCreateGraphicsPipelines");
}

void vulkan_variant_stop(void) {
    vkDestroyShaderModule(vulkan.device, vulkan.shader, NULL);
    vkDestroyCommandPool(vulkan.device, vulkan.command_pool, NULL);
    vkDestroyDescriptorPool(vulkan.device, vulkan.descriptor_pool, NULL);
}
