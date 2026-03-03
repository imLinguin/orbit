#include "vulkan_dispatch.h"

orbitInstanceDispatchTable fillInstanceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance) {
    orbitInstanceDispatchTable table;

    table.GetInstanceProcAddr = query;
    table.EnumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)query(instance, "vkEnumeratePhysicalDevices");
    table.DestroyInstance = (PFN_vkDestroyInstance)query(instance, "vkDestroyInstance");
    return table;
}

orbitPhysicalDeviceDispatchTable fillPhysicalDeviceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance) {
    orbitPhysicalDeviceDispatchTable table;

    table.GetPhysicalDeviceQueueFamilyProperties = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)query(instance, "vkGetPhysicalDeviceQueueFamilyProperties");

    return table;
}

orbitDeviceDispatchTable fillDeviceDispatchTable(PFN_vkGetDeviceProcAddr query, VkDevice device) {
    orbitDeviceDispatchTable table;

    table.GetDeviceProcAddr = query;
    table.DestroyDevice = (PFN_vkDestroyDevice)query(device, "vkDestroyDevice");
    table.CreateSwapchainKHR = (PFN_vkCreateSwapchainKHR)query(device, "vkCreateSwapchainKHR");
    table.DestroySwapchainKHR = (PFN_vkDestroySwapchainKHR)query(device, "vkDestroySwapchainKHR");
    table.GetDeviceQueue = (PFN_vkGetDeviceQueue)query(device, "vkGetDeviceQueue");
    table.QueuePresentKHR = (PFN_vkQueuePresentKHR)query(device, "vkQueuePresentKHR");

    return table;
}
