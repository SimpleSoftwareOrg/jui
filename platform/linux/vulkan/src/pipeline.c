#include <stddef.h>

#include "internal.h"

static VkPipelineVertexInputStateCreateInfo instance_input(void) {
    static const VkVertexInputBindingDescription binding = {0, sizeof(struct render_instance), VK_VERTEX_INPUT_RATE_INSTANCE};
    static const VkVertexInputAttributeDescription attributes[vulkan_attribute_count] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(struct render_instance, rect)},
        {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(struct render_instance, radii)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(struct render_instance, params)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(struct render_instance, extra)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(struct render_instance, clip)},
        {5, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(struct render_instance, fill)},
        {6, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(struct render_instance, edge)},
    };
    VkPipelineVertexInputStateCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &binding,
        .vertexAttributeDescriptionCount = vulkan_attribute_count,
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
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    return blend;
}

bool vulkan_start_pipeline(void) {
    VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .pName = "quad_vertex"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .pName = "quad_fragment"},
    };
    VkPipelineVertexInputStateCreateInfo vertex_input = instance_input();
    VkPipelineInputAssemblyStateCreateInfo assembly = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
    VkPipelineViewportStateCreateInfo viewport_state = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic_state = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dynamic};
    VkPipelineRasterizationStateCreateInfo rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo multisample = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend = premultiplied_blend();
    VkPipelineColorBlendStateCreateInfo colour_blend = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend};
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &assembly,
        .pViewportState = &viewport_state,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pColorBlendState = &colour_blend,
        .pDynamicState = &dynamic_state,
        .layout = vulkan.pipeline_layout,
        .renderPass = vulkan.render_pass,
    };
    return vulkan_variant_pipeline(&info, stages);
}
