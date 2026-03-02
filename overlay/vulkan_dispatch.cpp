#include "vulkan_dispatch.h"

orbitInstanceDispatchTable fillInstanceDispatchTable(PFN_vkGetInstanceProcAddr query, VkInstance instance) {
    orbitInstanceDispatchTable table;

    table.GetInstanceProcAddr = query;
    table.EnumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)query(instance, "vkEnumeratePhysicalDevices");
    table.DestroyInstance = (PFN_vkDestroyInstance)query(instance, "vkDestroyInstance");
    return table;
}
orbitDeviceDispatchTable fillDeviceDispatchTable(PFN_vkGetDeviceProcAddr query, VkDevice device) {
    orbitDeviceDispatchTable table;

    table.GetDeviceProcAddr = query;
    table.DestroyDevice = (PFN_vkDestroyDevice)query(device, "vkDestroyDevice");
    return table;
}