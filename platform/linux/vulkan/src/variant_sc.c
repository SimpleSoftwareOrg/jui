#include <stdio.h>
#include <string.h>

#include "internal.h"

enum sc_limits { sc_command_pool_bytes = 1 << 18, sc_fault_limit = 16 };

static const uint8_t pipeline_cache_bytes[] = {
#include "quad_cache.h"
};

static const uint8_t pipeline_identifier[VK_UUID_SIZE] = {'J', 'U', 'I', '-', 'Q', 'U', 'A', 'D', '-', 'P', 'I', 'P', 'E', '-', '0', '2'};

static VkPipelineCacheCreateInfo cache_info;
static VkPipelinePoolSize pool_size;
static VkDeviceObjectReservationCreateInfo reservation;
static VkPhysicalDeviceVulkanSC10Features features;
static VkCommandPoolMemoryReservationCreateInfo pool_reservation;

uint32_t vulkan_variant_api_version(void) {
    return VKSC_API_VERSION_1_0;
}

static VkDeviceSize pool_entry_size(void) {
    VkPipelineCacheHeaderVersionSafetyCriticalOne header;
    memcpy(&header, pipeline_cache_bytes, sizeof header);
    for (uint32_t index = 0; index < header.pipelineIndexCount; index++) {
        VkPipelineCacheSafetyCriticalIndexEntry entry;
        size_t offset = (size_t)header.pipelineIndexOffset + (size_t)index * header.pipelineIndexStride;
        memcpy(&entry, pipeline_cache_bytes + offset, sizeof entry);
        if (memcmp(entry.pipelineIdentifier, pipeline_identifier, VK_UUID_SIZE) == 0) {
            return entry.pipelineMemorySize;
        }
    }
    fprintf(stderr, "vulkan sc: the pipeline is not in the offline cache\n");
    return 0;
}

static void reserve_objects(void) {
    reservation = (VkDeviceObjectReservationCreateInfo){
        .sType = VK_STRUCTURE_TYPE_DEVICE_OBJECT_RESERVATION_CREATE_INFO,
        .pipelineCacheCreateInfoCount = 1,
        .pPipelineCacheCreateInfos = &cache_info,
        .pipelinePoolSizeCount = 1,
        .pPipelinePoolSizes = &pool_size,
        .commandBufferRequestCount = 1,
        .fenceRequestCount = 1,
        .deviceMemoryRequestCount = vulkan_buffer_count + vulkan_image_count,
        .bufferRequestCount = vulkan_buffer_count,
        .imageRequestCount = vulkan_image_count,
        .imageViewRequestCount = vulkan_image_count,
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
        .descriptorSetLayoutBindingRequestCount = vulkan_binding_count,
        .descriptorSetLayoutBindingLimit = vulkan_binding_count,
        .maxImageViewMipLevels = 1,
        .maxImageViewArrayLayers = 1,
    };
}

const void *vulkan_variant_device_chain(void) {
    cache_info = (VkPipelineCacheCreateInfo){
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .flags = VK_PIPELINE_CACHE_CREATE_READ_ONLY_BIT | VK_PIPELINE_CACHE_CREATE_USE_APPLICATION_STORAGE_BIT,
        .initialDataSize = sizeof pipeline_cache_bytes,
        .pInitialData = pipeline_cache_bytes,
    };
    pool_size = (VkPipelinePoolSize){.sType = VK_STRUCTURE_TYPE_PIPELINE_POOL_SIZE, .poolEntrySize = pool_entry_size(), .poolEntryCount = 1};
    reserve_objects();
    features = (VkPhysicalDeviceVulkanSC10Features){
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_SC_1_0_FEATURES, .pNext = &reservation, .shaderAtomicInstructions = VK_FALSE};
    return &features;
}

bool vulkan_variant_command_pool(VkCommandPoolCreateInfo *info) {
    pool_reservation = (VkCommandPoolMemoryReservationCreateInfo){
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_MEMORY_RESERVATION_CREATE_INFO,
        .commandPoolReservedSize = sc_command_pool_bytes,
        .commandPoolMaxCommandBuffers = 1,
    };
    info->pNext = &pool_reservation;
    return true;
}

bool vulkan_variant_pipeline(VkGraphicsPipelineCreateInfo *info, VkPipelineShaderStageCreateInfo *stages) {
    (void)stages;
    if (!vulkan_check(vkCreatePipelineCache(vulkan.device, &cache_info, NULL, &vulkan.pipeline_cache), "vkCreatePipelineCache")) {
        return false;
    }
    VkPipelineOfflineCreateInfo offline = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_OFFLINE_CREATE_INFO,
        .matchControl = VK_PIPELINE_MATCH_CONTROL_APPLICATION_UUID_EXACT_MATCH,
        .poolEntrySize = pool_size.poolEntrySize,
    };
    memcpy(offline.pipelineIdentifier, pipeline_identifier, VK_UUID_SIZE);
    info->pNext = &offline;
    return vulkan_check(vkCreateGraphicsPipelines(vulkan.device, vulkan.pipeline_cache, 1, info, NULL, &vulkan.pipeline), "vkCreateGraphicsPipelines");
}

void vulkan_variant_stop(void) {
    VkFaultData faults[sc_fault_limit];
    for (uint32_t index = 0; index < sc_fault_limit; index++) {
        faults[index] = (VkFaultData){.sType = VK_STRUCTURE_TYPE_FAULT_DATA};
    }
    uint32_t count = sc_fault_limit;
    VkBool32 unrecorded = VK_FALSE;
    if (vulkan_check(vkGetFaultData(vulkan.device, VK_FAULT_QUERY_BEHAVIOR_GET_AND_CLEAR_ALL_FAULTS, &unrecorded, &count, faults), "vkGetFaultData")) {
        vulkan.report.faults = count + (unrecorded == VK_TRUE ? 1u : 0u);
    }
    vkDestroyPipelineCache(vulkan.device, vulkan.pipeline_cache, NULL);
}
