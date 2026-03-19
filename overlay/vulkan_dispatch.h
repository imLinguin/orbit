#pragma once
#include <vulkan/vulkan.h>

typedef struct orbitInstanceDispatchTable {
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices;
    PFN_vkDestroyInstance DestroyInstance;
} orbitInstanceDispatchTable;


typedef struct orbitDeviceDispatchTable {
    PFN_vkGetDeviceProcAddr GetDeviceProcAddr;
    PFN_vkDestroyDevice DestroyDevice;
    PFN_vkCreateSwapchainKHR CreateSwapchainKHR;
    PFN_vkGetDeviceQueue GetDeviceQueue;
    PFN_vkQueuePresentKHR QueuePresentKHR;
    PFN_vkDestroySwapchainKHR DestroySwapchainKHR;
    PFN_vkCreateImage CreateImage;
    PFN_vkDestroyImage DestroyImage;
    PFN_vkGetMemoryFdPropertiesKHR GetMemoryFdPropertiesKHR;
    PFN_vkAllocateMemory AllocateMemory;
    PFN_vkFreeMemory FreeMemory;
    PFN_vkBindImageMemory BindImageMemory;
    PFN_vkCreateShaderModule CreateShaderModule;
} orbitDeviceDispatchTable;

typedef struct orbitPhysicalDeviceDispatchTable {
    PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties;
} orbitPhysicalDeviceDispatchTable;

orbitInstanceDispatchTable fillInstanceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance);
orbitPhysicalDeviceDispatchTable fillPhysicalDeviceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance);
orbitDeviceDispatchTable fillDeviceDispatchTable(PFN_vkGetDeviceProcAddr query, VkDevice device);
