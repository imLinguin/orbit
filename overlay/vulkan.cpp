#include <cstring>
#include <iostream>
#include <cassert>
#include <string>
#include <mutex>
#include <vector>
#include <unordered_map>

#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>

#include "vulkan_dispatch.h"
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

    VkResult result = nextCreateInstance(pCreateInfo, pAllocator, pInstance);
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

    chain_info->u.pLayerInfo = chain_info->u.pLayerInfo->pNext;

    VkResult result = nextCreateDevice(physicalDevice, pCreateInfo, pAllocator, pDevice);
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

    // Query swapchain info like size

    VkResult result = device_data->vtable.CreateSwapchainKHR(device, pCreateInfo, pAllocator, pSwapchain);
    if (result != VK_SUCCESS) return result;

    // Send event to CEF on resize
    auto *swapchain_data = new orbitSwapchainData{device_data, *pSwapchain, pCreateInfo->imageExtent};
    orbit_vk_map_add((uint64_t)swapchain_data->swapchain, swapchain_data);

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

    // Record our command buffers if needed
    int fd;
    read_fd(ipc_socket, &fd, nullptr, 0);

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