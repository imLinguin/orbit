#pragma once
#include <vulkan/vulkan.h>

typedef struct {
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices;
    PFN_vkDestroyInstance DestroyInstance;
} orbitInstanceDispatchTable;


typedef struct {
    PFN_vkGetDeviceProcAddr GetDeviceProcAddr;
    PFN_vkDestroyDevice DestroyDevice;
} orbitDeviceDispatchTable;


orbitInstanceDispatchTable fillInstanceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance);
orbitDeviceDispatchTable fillDeviceDispatchTable(PFN_vkGetDeviceProcAddr query, VkDevice device);