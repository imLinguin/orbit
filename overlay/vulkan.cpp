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

#define ORBIT_PUBLIC __attribute__ ((visibility ("default")))

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetInstanceProcAddr(
    VkInstance                                  instance,
    const char*                                 pName);

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetDeviceProcAddr(
    VkDevice                                    device,
    const char*                                 pName);


struct orbitInstanceData{
    VkInstance instance;
    orbitInstanceDispatchTable vtable;

    orbitInstanceData(const orbitInstanceData&) = delete;
    void operator=(const orbitInstanceData&) = delete;
};

struct orbitDeviceData{
    VkDevice device;
    orbitInstanceData* instance;
    orbitDeviceDispatchTable vtable;

    orbitDeviceData(const orbitDeviceData&) = delete;
    void operator=(const orbitDeviceData&) = delete;
};


std::mutex map_lock;
std::unordered_map<uint64_t, void *> object_map;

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
    orbitInstanceData *data = new orbitInstanceData{*pInstance, table};
    orbit_vk_map_add((uint64_t)(*pInstance), data);
    orbit_vk_map_physical_devices(data, false);

    return result;
}

static void orbitDestroyInstance(
    VkInstance                                  instance,
    const VkAllocationCallbacks*                pAllocator) {

    orbitInstanceData *data = (orbitInstanceData*)orbit_vk_map_get((uint64_t)(instance));
    orbit_vk_map_physical_devices(data, true);
    data->vtable.DestroyInstance(instance, pAllocator);
    orbit_vk_map_erase((uint64_t)(instance));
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

    orbitDeviceDispatchTable table = fillDeviceDispatchTable(nextGetDeviceProcAddr, *pDevice);
    orbitDeviceData *data = new orbitDeviceData{*pDevice, instance_data, table};
    orbit_vk_map_add(((uint64_t)data->device), data);

    return result;
}

static void orbitDestroyDevice(
    VkDevice                                    device,
    const VkAllocationCallbacks*                pAllocator) {
    orbitDeviceData *device_data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);
    device_data->vtable.DestroyDevice(device, pAllocator);
    orbit_vk_map_erase((uint64_t)device);
    delete device_data;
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
    
    if (instance == NULL) return NULL;

    orbitInstanceData *data = (orbitInstanceData*)orbit_vk_map_get((uint64_t)instance);
    if(data->vtable.GetInstanceProcAddr == NULL) return NULL;
    return data->vtable.GetInstanceProcAddr(instance, pName);
}

extern "C" ORBIT_PUBLIC VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL orbitGetDeviceProcAddr(
    VkDevice                                    device,
    const char*                                 pName) {

    void* ptr = lookup_function(pName);
    if (ptr) return reinterpret_cast<PFN_vkVoidFunction>(ptr);
    
    if (device == NULL) return NULL;

    orbitDeviceData *data = (orbitDeviceData*)orbit_vk_map_get((uint64_t)device);
    if(data->vtable.GetDeviceProcAddr == NULL) return NULL;
    return data->vtable.GetDeviceProcAddr(device, pName);

}