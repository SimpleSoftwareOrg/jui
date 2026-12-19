#include <stdio.h>
#include <string.h>

#include "internal.h"

struct vulkan_state vulkan;

static const char *const validation_layer = "VK_LAYER_KHRONOS_validation";

bool vulkan_check(VkResult result, const char *what) {
    if (result == VK_SUCCESS) {
        return true;
    }
    fprintf(stderr, "vulkan: %s failed (VkResult %d)\n", what, (int)result);
    vulkan.failed = true;
    return false;
}

static VKAPI_ATTR VkBool32 VKAPI_CALL on_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types,
                                                  const VkDebugUtilsMessengerCallbackDataEXT *data, void *context) {
    (void)context;
    bool error = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0;
    bool counted = error || (types & (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT)) != 0;
    vulkan.report.validation_messages += counted ? 1u : 0u;
    fprintf(stderr, "vulkan %s: %s\n", counted ? (error ? "validation error" : "validation warning") : "loader note", data->pMessage);
    return VK_FALSE;
}

static VkDebugUtilsMessengerCreateInfoEXT messenger_info(void) {
    VkDebugUtilsMessengerCreateInfoEXT info = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = on_message,
    };
    return info;
}

static bool create_messenger(const VkDebugUtilsMessengerCreateInfoEXT *info) {
    PFN_vkCreateDebugUtilsMessengerEXT create =
        (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(vulkan.instance, "vkCreateDebugUtilsMessengerEXT");
    if (create == NULL) {
        fprintf(stderr, "vulkan: no vkCreateDebugUtilsMessengerEXT\n");
        return false;
    }
    return vulkan_check(create(vulkan.instance, info, NULL, &vulkan.messenger), "vkCreateDebugUtilsMessengerEXT");
}

static bool create_validated_instance(const VkApplicationInfo *application) {
    VkDebugUtilsMessengerCreateInfoEXT messenger = messenger_info();
    const char *layers[] = {validation_layer};
#ifdef JUI_VULKAN_SC
    const char *extensions[] = {VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
    const void *chain = &messenger;
#else
    const char *extensions[] = {VK_EXT_DEBUG_UTILS_EXTENSION_NAME, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME};
    static const VkValidationFeatureEnableEXT enabled[] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
    VkValidationFeaturesEXT features = {
        .sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT, .pNext = &messenger, .enabledValidationFeatureCount = 1, .pEnabledValidationFeatures = enabled};
    const void *chain = &features;
#endif
    VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = chain,
        .pApplicationInfo = application,
        .enabledLayerCount = 1,
        .ppEnabledLayerNames = layers,
        .enabledExtensionCount = sizeof extensions / sizeof extensions[0],
        .ppEnabledExtensionNames = extensions,
    };
    return vulkan_check(vkCreateInstance(&info, NULL, &vulkan.instance), "vkCreateInstance with validation") && create_messenger(&messenger);
}

bool vulkan_start_instance(void) {
    VkApplicationInfo application = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "jui",
        .pEngineName = "jui",
        .apiVersion = vulkan_variant_api_version(),
    };
    if (vulkan.config.validate) {
        return create_validated_instance(&application);
    }
    VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &application};
    return vulkan_check(vkCreateInstance(&info, NULL, &vulkan.instance), "vkCreateInstance");
}

static bool graphics_family(VkPhysicalDevice physical, uint32_t *family) {
    VkQueueFamilyProperties families[vulkan_family_limit];
    uint32_t count = vulkan_family_limit;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
    for (uint32_t index = 0; index < count; index++) {
        if ((families[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) {
            *family = index;
            return true;
        }
    }
    return false;
}

static bool select_physical(void) {
    VkPhysicalDevice devices[vulkan_device_limit];
    uint32_t count = vulkan_device_limit;
    if (!vulkan_check(vkEnumeratePhysicalDevices(vulkan.instance, &count, devices), "vkEnumeratePhysicalDevices")) {
        return false;
    }
    for (uint32_t index = 0; index < count; index++) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(devices[index], &properties);
        bool allowed = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU || vulkan.config.hardware;
        if (allowed && graphics_family(devices[index], &vulkan.queue_family)) {
            vulkan.physical = devices[index];
            snprintf(vulkan.report.device_name, sizeof vulkan.report.device_name, "%s", properties.deviceName);
            vkGetPhysicalDeviceMemoryProperties(vulkan.physical, &vulkan.memory_properties);
            return true;
        }
    }
    fprintf(stderr, "vulkan: no CPU device (lavapipe); a hardware GPU is selected only with config.hardware\n");
    return false;
}

bool vulkan_start_device(void) {
    if (!select_physical()) {
        return false;
    }
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = vulkan.queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = vulkan_variant_device_chain(),
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue,
    };
    if (!vulkan_check(vkCreateDevice(vulkan.physical, &info, NULL, &vulkan.device), "vkCreateDevice")) {
        return false;
    }
    vkGetDeviceQueue(vulkan.device, vulkan.queue_family, 0, &vulkan.queue);
    return true;
}

VkDeviceMemory vulkan_allocate(VkMemoryRequirements requirements, VkMemoryPropertyFlags wanted) {
    VkDeviceMemory memory = VK_NULL_HANDLE;
    for (uint32_t index = 0; index < vulkan.memory_properties.memoryTypeCount; index++) {
        bool allowed = (requirements.memoryTypeBits & (1u << index)) != 0;
        if (allowed && (vulkan.memory_properties.memoryTypes[index].propertyFlags & wanted) == wanted) {
            VkMemoryAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = requirements.size, .memoryTypeIndex = index};
            if (vulkan_check(vkAllocateMemory(vulkan.device, &info, NULL, &memory), "vkAllocateMemory")) {
                vulkan.report.device_bytes += requirements.size;
            }
            return memory;
        }
    }
    fprintf(stderr, "vulkan: no memory type\n");
    vulkan.failed = true;
    return memory;
}

bool vulkan_renderer_start(const struct vulkan_renderer_config *config) {
    memset(&vulkan, 0, sizeof vulkan);
    vulkan.config = *config;
    return vulkan_start_instance() && vulkan_start_device() && vulkan_start_resources() && vulkan_start_pipeline() && !vulkan.failed;
}

struct vulkan_renderer_report vulkan_renderer_report(void) {
    return vulkan.report;
}

void vulkan_renderer_stop(void) {
    if (vulkan.device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(vulkan.device);
        vulkan_variant_stop();
        vulkan_stop_resources();
        vkDestroyDevice(vulkan.device, NULL);
    }
    if (vulkan.messenger != VK_NULL_HANDLE) {
        PFN_vkDestroyDebugUtilsMessengerEXT destroy =
            (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(vulkan.instance, "vkDestroyDebugUtilsMessengerEXT");
        destroy(vulkan.instance, vulkan.messenger, NULL);
    }
    if (vulkan.instance != VK_NULL_HANDLE) {
        vkDestroyInstance(vulkan.instance, NULL);
    }
}
