#include <cstring>
#include <iostream>
#include <cassert>
#include <string>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <unistd.h>

#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>

#include "vulkan_dispatch.h"
#include "shaders.h"
#include "common/ipc.h"

#define ORBIT_PUBLIC __attribute__ ((visibility ("default")))

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetInstanceProcAddr(
    VkInstance                                  instance,
    const char*                                 pName);

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetDeviceProcAddr(
    VkDevice                                    device,
    const char*                                 pName);


typedef struct orbitInstanceData {
    VkInstance instance;
    orbitInstanceDispatchTable vtable;
    orbitPhysicalDeviceDispatchTable pdvtable;

} orbitInstanceData;

struct orbitQueueData;
typedef struct orbitDeviceData {
    PFN_vkSetDeviceLoaderData SetLoaderData;

    VkDevice device;
    VkPhysicalDevice physicalDevice;
    orbitInstanceData* instance;
    orbitDeviceDispatchTable vtable;

    orbitQueueData* graphicsQueue;
    std::vector<orbitQueueData *> queues;
} orbitDeviceData;

typedef struct orbitQueueData {
    orbitDeviceData *device;
    VkQueue queue;
    VkQueueFlags flags;

    uint32_t index;
} orbitQueueData;


typedef struct orbitSwapchainData {
    orbitDeviceData *device;
    VkSwapchainKHR swapchain;

    VkExtent2D extent;
    VkFormat format;
} orbitSwapchainData;


std::mutex map_lock;
std::unordered_map<uint64_t, void *> object_map;
const char* SOCKET = "/tmp/orbit_vulkan_layer.sock";
int ipc_socket = -1;

static void orbit_vk_map_add(uint64_t ptr, void* obj) {
    std::lock_guard<std::mutex> lock(map_lock);
    object_map[ptr] = obj;
}

static void* orbit_vk_map_get(uint64_t ptr) {
    std::lock_guard<std::mutex> lock(map_lock);
    return object_map[ptr];
}

static void orbit_vk_map_erase(uint64_t ptr) {
    std::lock_guard<std::mutex> lock(map_lock);
    object_map.erase(ptr);
}

static void orbit_vk_map_physical_devices(orbitInstanceData* data, bool unmap) {
    uint32_t count = 0;
    data->vtable.EnumeratePhysicalDevices(data->instance, &count, nullptr);

    std::vector<VkPhysicalDevice> physicalDevices(count);
    data->vtable.EnumeratePhysicalDevices(data->instance, &count, physicalDevices.data());

    for (uint32_t i = 0; i < count; i++) {
        if (unmap) orbit_vk_map_erase((uint64_t)physicalDevices[i]);
        else orbit_vk_map_add((uint64_t)physicalDevices[i], data);
    }
}

static void orbit_map_device_queues(orbitDeviceData* data, const VkDeviceCreateInfo *pCreateInfo) {
    uint32_t queues = 0;
    for (uint32_t i = 0; i < pCreateInfo->queueCreateInfoCount; i++) {
        queues += pCreateInfo->pQueueCreateInfos[i].queueCount;
    }
    data->queues.resize(queues);

    orbitInstanceData *instanceData = data->instance;
    uint32_t propsCount = 0;
    instanceData->pdvtable.GetPhysicalDeviceQueueFamilyProperties(data->physicalDevice, &propsCount, nullptr);
    std::vector<VkQueueFamilyProperties> props(propsCount);
    instanceData->pdvtable.GetPhysicalDeviceQueueFamilyProperties(data->physicalDevice, &propsCount, props.data());

    uint32_t queueIndex = 0;
    for (uint32_t i = 0; i < pCreateInfo->queueCreateInfoCount; i++) {
        for (uint32_t j = 0; j < pCreateInfo->pQueueCreateInfos[i].queueCount; j++) {
            VkQueue queue;
            data->vtable.GetDeviceQueue(data->device, pCreateInfo->pQueueCreateInfos[i].queueFamilyIndex, j, &queue);

            data->SetLoaderData(data->device, queue);
            auto *queueData = new orbitQueueData{
                data,
                queue,
                props[pCreateInfo->pQueueCreateInfos[i].queueFamilyIndex].queueFlags,
                pCreateInfo->pQueueCreateInfos[i].queueFamilyIndex
            };
            if (queueData->flags & VK_QUEUE_GRAPHICS_BIT)
                data->graphicsQueue = queueData;
            data->queues[queueIndex++] = queueData;
            orbit_vk_map_add((uint64_t)queueData->queue, queueData);
        }
    }
}

static VkResult orbitCreateInstance(
    const VkInstanceCreateInfo*                 pCreateInfo,
    const VkAllocationCallbacks*                pAllocator,
    VkInstance*                                 pInstance) {

    VkLayerInstanceCreateInfo *chain_info = nullptr;
    for (VkBaseOutStructure *i = (VkBaseOutStructure*)pCreateInfo; i; i = i->pNext) {
        if (i->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO && ((VkLayerInstanceCreateInfo *)i)->function == VK_LAYER_LINK_INFO) {
            chain_info = (VkLayerInstanceCreateInfo *)i;
        }
    }
    assert(chain_info);
    assert(chain_info->u.pLayerInfo);

    PFN_vkGetInstanceProcAddr nextGetInstanceProcAddr = chain_info->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkCreateInstance nextCreateInstance = (PFN_vkCreateInstance)nextGetInstanceProcAddr(NULL, "vkCreateInstance");
    if (nextCreateInstance == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    chain_info->u.pLayerInfo = chain_info->u.pLayerInfo->pNext;

    // FIXME: This is hacky, be more graceful before using this layer more.
    // Lots of featres became core in Vulkan 1.1 so I'm using this with vkcube for debugging
    VkApplicationInfo appInfo = *pCreateInfo->pApplicationInfo;
    if (appInfo.apiVersion < VK_API_VERSION_1_1)
        appInfo.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = pCreateInfo->pNext,
        .flags = pCreateInfo->flags,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = pCreateInfo->enabledLayerCount,
        .ppEnabledLayerNames = pCreateInfo->ppEnabledLayerNames,
        .enabledExtensionCount = pCreateInfo->enabledExtensionCount,
        .ppEnabledExtensionNames = pCreateInfo->ppEnabledExtensionNames,
    };
    std::vector<const char *> enabledExtensions = std::vector(pCreateInfo->ppEnabledExtensionNames, pCreateInfo->ppEnabledExtensionNames + pCreateInfo->enabledExtensionCount);
    enabledExtensions.push_back(VK_KHR_EXTERNAL_MEMORY_CAPABILITIES_EXTENSION_NAME);
    createInfo.enabledExtensionCount = enabledExtensions.size();
    createInfo.ppEnabledExtensionNames = enabledExtensions.data();
    // END of hack

    VkResult result = nextCreateInstance(&createInfo, pAllocator, pInstance);
    if (result != VK_SUCCESS) return result;

    orbitInstanceDispatchTable table = fillInstanceDispatchTable(nextGetInstanceProcAddr, *pInstance);
    orbitPhysicalDeviceDispatchTable pTable = fillPhysicalDeviceDispatchTable(nextGetInstanceProcAddr, *pInstance);
    orbitInstanceData *data = new orbitInstanceData{*pInstance, table, pTable};
    orbit_vk_map_add((uint64_t)(*pInstance), data);
    orbit_vk_map_physical_devices(data, false);

    ipc_socket = create_socket(SOCKET);

    return result;
}

static void orbitDestroyInstance(
    VkInstance                                  instance,
    const VkAllocationCallbacks*                pAllocator) {

    orbitInstanceData *data = (orbitInstanceData*)orbit_vk_map_get((uint64_t)(instance));
    orbit_vk_map_physical_devices(data, true);
    data->vtable.DestroyInstance(instance, pAllocator);
    orbit_vk_map_erase((uint64_t)(instance));
    close_socket(ipc_socket);

    delete data;
}

static VkResult orbitCreateDevice(
    VkPhysicalDevice                            physicalDevice,
    const VkDeviceCreateInfo*                   pCreateInfo,
    const VkAllocationCallbacks*                pAllocator,
    VkDevice*                                   pDevice) {

    orbitInstanceData *instance_data = (orbitInstanceData*)orbit_vk_map_get((uint64_t)physicalDevice);
    VkLayerDeviceCreateInfo *chain_info = nullptr;
    for (VkBaseOutStructure *i = (VkBaseOutStructure*)pCreateInfo; i; i = i->pNext) {
        if (i->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && ((VkLayerDeviceCreateInfo *)i)->function == VK_LAYER_LINK_INFO) {
            chain_info = (VkLayerDeviceCreateInfo *)i;
        }
    }
    assert(chain_info);
    assert(chain_info->u.pLayerInfo);
    PFN_vkGetInstanceProcAddr nextGetInstanceProcAddr = chain_info->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr nextGetDeviceProcAddr = chain_info->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    PFN_vkCreateDevice nextCreateDevice = (PFN_vkCreateDevice)nextGetInstanceProcAddr(instance_data->instance, "vkCreateDevice");
    if (nextCreateDevice == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    // FIXME: We should probably create our own logical device
    VkDeviceCreateInfo createInfo = *pCreateInfo;
    std::vector<const char *> enabledExtensions = std::vector(pCreateInfo->ppEnabledExtensionNames, pCreateInfo->ppEnabledExtensionNames + pCreateInfo->enabledExtensionCount);
    enabledExtensions.push_back(VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME);
    enabledExtensions.push_back(VK_KHR_EXTERNAL_MEMORY_EXTENSION_NAME);
    enabledExtensions.push_back(VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME);
    enabledExtensions.push_back(VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME);
    enabledExtensions.push_back(VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME);

    createInfo.enabledExtensionCount = enabledExtensions.size();
    createInfo.ppEnabledExtensionNames = enabledExtensions.data();

    chain_info->u.pLayerInfo = chain_info->u.pLayerInfo->pNext;

    VkResult result = nextCreateDevice(physicalDevice, &createInfo, pAllocator, pDevice);
    if (result != VK_SUCCESS) return result;

    VkLayerDeviceCreateInfo *load_data_info = nullptr;
    for (VkBaseOutStructure *i = (VkBaseOutStructure*)pCreateInfo; i; i = i->pNext) {
        if (i->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && ((VkLayerDeviceCreateInfo *)i)->function == VK_LOADER_DATA_CALLBACK) {
            load_data_info = (VkLayerDeviceCreateInfo *)i;
        }
    }

    orbitDeviceDispatchTable table = fillDeviceDispatchTable(nextGetDeviceProcAddr, *pDevice);
    orbitDeviceData *data = new orbitDeviceData{load_data_info->u.pfnSetDeviceLoaderData, *pDevice, physicalDevice, instance_data, table, nullptr, {}};
    orbit_vk_map_add(((uint64_t)data->device), data);

    orbit_map_device_queues(data, pCreateInfo);

    return result;
}

static void orbitDestroyDevice(
    VkDevice                                    device,
    const VkAllocationCallbacks*                pAllocator) {
    orbitDeviceData *device_data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);

    for (auto queue : device_data->queues) {
        orbit_vk_map_erase((uint64_t)queue->queue);
        delete queue;
    }

    device_data->vtable.DestroyDevice(device, pAllocator);
    orbit_vk_map_erase((uint64_t)device);
    delete device_data;
}

static VkResult orbitCreateSwapchainKHR(
    VkDevice device,
    const VkSwapchainCreateInfoKHR* pCreateInfo,
    const VkAllocationCallbacks* pAllocator,
    VkSwapchainKHR* pSwapchain) {
    orbitDeviceData *device_data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);

    VkResult result = device_data->vtable.CreateSwapchainKHR(device, pCreateInfo, pAllocator, pSwapchain);
    if (result != VK_SUCCESS) return result;

    if (pCreateInfo->oldSwapchain) {
        auto *swapchain_data = (orbitSwapchainData*)orbit_vk_map_get((uint64_t)pCreateInfo->oldSwapchain);
        auto *new_swapchain_data = new orbitSwapchainData{};
        *new_swapchain_data = *swapchain_data;

        new_swapchain_data->extent = pCreateInfo->imageExtent;
        new_swapchain_data->format = pCreateInfo->imageFormat;
        new_swapchain_data->swapchain = *pSwapchain;
        orbit_vk_map_add((uint64_t)new_swapchain_data->swapchain, new_swapchain_data);
    } else {
        // Query swapchain info like size
        auto *swapchain_data = new orbitSwapchainData{device_data, *pSwapchain, pCreateInfo->imageExtent, pCreateInfo->imageFormat};
        orbit_vk_map_add((uint64_t)swapchain_data->swapchain, swapchain_data);

        // Setup our pipeline
        VkShaderModule vertModule{}, fragModule{};
        VkShaderModuleCreateInfo vertInfo {
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .codeSize = sizeof(shader_code_vert),
            .pCode = shader_code_vert
        };
        device_data->vtable.CreateShaderModule(device, &vertInfo, nullptr, &vertModule);
        VkShaderModuleCreateInfo fragInfo {
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .codeSize = sizeof(shader_code_frag),
            .pCode = shader_code_frag
        };
        device_data->vtable.CreateShaderModule(device, &fragInfo, nullptr, &fragModule);

        VkPipelineLayoutCreateInfo layoutCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .setLayoutCount = 0,
            .pSetLayouts = nullptr,
            .pushConstantRangeCount = 0,
            .pPushConstantRanges = nullptr
        };

        VkAttachmentDescription attachment {
            .format = swapchain_data->format,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
        };


        VkAttachmentReference attachmentReference {
            .attachment = 0,
            .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        };
        VkSubpassDescription subpass {
            .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
            .colorAttachmentCount = 1,
            .pColorAttachments = &attachmentReference,
        };

        VkSubpassDependency dependency {
            .srcSubpass = VK_SUBPASS_EXTERNAL,
            .dstSubpass = 0,
            .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            .srcAccessMask = 0,
            .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
        };

        VkRenderPassCreateInfo renderPassCreateInfo {
            .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .attachmentCount = 1,
            .pAttachments = &attachment,
            .subpassCount = 1,
            .pSubpasses = &subpass,
            .dependencyCount = 1,
            .pDependencies = &dependency,
        };
    }



    // TODO: Send event to CEF on resize

    return result;
}

static void orbitDestroySwapchainKHR(
    VkDevice device,
    VkSwapchainKHR swapchain,
    const VkAllocationCallbacks* pAllocator) {
    if (swapchain == VK_NULL_HANDLE) {
        orbitDeviceData *device_data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);
        device_data->vtable.DestroySwapchainKHR(device, swapchain, pAllocator);
        return;
    }

    auto *swapchain_data = (orbitSwapchainData*)orbit_vk_map_get((uint64_t)swapchain);
    swapchain_data->device->vtable.DestroySwapchainKHR(device, swapchain, pAllocator);
    orbit_vk_map_erase((uint64_t)swapchain);
    delete swapchain_data;
}

static VkResult orbitQueuePresentKHR(
    VkQueue queue,
    const VkPresentInfoKHR* pPresentInfo) {
    orbitQueueData *queue_data = (orbitQueueData*)orbit_vk_map_get((uint64_t)queue);
    VkDevice device = queue_data->device->device;
    // Record our command buffers if needed
    static int fds[4] = {-1, -1, -1, -1};
    cef_paint paint_info{};

    if (read_fds(ipc_socket, 4, fds, sizeof(paint_info), &paint_info)) {
        std::cout << "Got paint event " << paint_info.format << std::endl;
        VkSubresourceLayout planes[4]{};
        for (uint32_t i = 0; i < paint_info.plane_count; i++) {
            planes[i].offset = paint_info.planes[i].offset;
            planes[i].rowPitch = paint_info.planes[i].stride;
            planes[i].size = 0;
            planes[i].arrayPitch = 0;
            planes[i].depthPitch = 0;
        }

        VkImageDrmFormatModifierExplicitCreateInfoEXT imageFormatCreateInfo {
            .sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT,
            .pNext = nullptr,
            .drmFormatModifier =  paint_info.modifier,
            .drmFormatModifierPlaneCount = paint_info.plane_count,
            .pPlaneLayouts = planes
        };

        VkExternalMemoryImageCreateInfo externalMemoryImageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,
            .pNext = &imageFormatCreateInfo,
            .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT
        };

        uint32_t width = 2048;
        uint32_t height = 2048;

        VkImageCreateInfo imageCreateInfo {
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .pNext = &externalMemoryImageCreateInfo,
            .flags = 0,
            .imageType = VK_IMAGE_TYPE_2D,
            .format = VK_FORMAT_B8G8R8A8_SRGB,
            .extent = { width, height, 1},
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT,
            .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };

        VkImage img;
        VkResult imgResult = queue_data->device->vtable.CreateImage(device, &imageCreateInfo, nullptr, &img);
        if (imgResult != VK_SUCCESS) {
            std::cerr << "Error creating an image " << imgResult << std::endl;
        }

        VkMemoryFdPropertiesKHR memoryFdPropertiesKHR {
            .sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR,
        };
        queue_data->device->vtable.GetMemoryFdPropertiesKHR(device, VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, fds[0], &memoryFdPropertiesKHR);

        uint32_t memoryTypeIndex = 0;
        for (uint32_t i = 0; i < 32; i++) {
            if ((memoryFdPropertiesKHR.memoryTypeBits & (1 << i))) {
                memoryTypeIndex = i;
                break;
            }
        }

        VkImportMemoryFdInfoKHR memoryFdInfo{
            .sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,
            .pNext = nullptr,
            .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
            .fd = fds[0]
        };

        VkMemoryDedicatedAllocateInfo dedicatedAllocateInfo{
            .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,
            .pNext = &memoryFdInfo,
            .image = img,
            .buffer = VK_NULL_HANDLE
        };

        VkMemoryAllocateInfo allocInfo{
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .pNext = &dedicatedAllocateInfo,
            .allocationSize = width * height * 4,
            .memoryTypeIndex = memoryTypeIndex
        };

        VkDeviceMemory imageMemory;
        queue_data->device->vtable.AllocateMemory(device, &allocInfo, nullptr, &imageMemory);
        if (queue_data->device->vtable.BindImageMemory(device, img, imageMemory, 0) != VK_SUCCESS) {
            queue_data->device->vtable.FreeMemory(device, imageMemory, nullptr);
            std::cerr << "Error binding memory to the image" << std::endl;
        }

        queue_data->device->vtable.DestroyImage(device, img, nullptr);
        queue_data->device->vtable.FreeMemory(device, imageMemory, nullptr);
    }

    return queue_data->device->vtable.QueuePresentKHR(queue, pPresentInfo);
}

static const struct {
    const char *name;
    void *ptr;
} function_table[] = {
    { "vkGetInstanceProcAddr", (void *)orbitGetInstanceProcAddr },
    { "vkGetDeviceProcAddr", (void *)orbitGetDeviceProcAddr },

    { "vkCreateInstance", (void *)orbitCreateInstance },
    { "vkDestroyInstance", (void *)orbitDestroyInstance },

    { "vkCreateDevice", (void *)orbitCreateDevice },
    { "vkDestroyDevice", (void *)orbitDestroyDevice },

    { "vkCreateSwapchainKHR", (void*)orbitCreateSwapchainKHR },
    { "vkDestroySwapchainKHR", (void*)orbitDestroySwapchainKHR },
    { "vkQueuePresentKHR", (void*)orbitQueuePresentKHR },

};

static void *lookup_function(const char *name) {
    std::string func(name);

    for (uint32_t i = 0; i < sizeof(function_table) / sizeof(function_table[0]); i++) {
        if (strcmp(name, function_table[i].name) == 0) return function_table[i].ptr;
    }

    return nullptr;
}

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetInstanceProcAddr(
    VkInstance                                  instance,
    const char*                                 pName) {

    void* ptr = lookup_function(pName);
    if (ptr) return reinterpret_cast<PFN_vkVoidFunction>(ptr);

    if (instance == nullptr) return nullptr;

    orbitInstanceData *data = (orbitInstanceData*)orbit_vk_map_get((uint64_t)instance);
    if(data->vtable.GetInstanceProcAddr == nullptr) return nullptr;
    return data->vtable.GetInstanceProcAddr(instance, pName);
}

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetDeviceProcAddr(
    VkDevice                                    device,
    const char*                                 pName) {

    void* ptr = lookup_function(pName);
    if (ptr) return reinterpret_cast<PFN_vkVoidFunction>(ptr);

    if (device == nullptr) return nullptr;

    orbitDeviceData *data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);
    if(data->vtable.GetDeviceProcAddr == nullptr) return nullptr;
    return data->vtable.GetDeviceProcAddr(device, pName);

}