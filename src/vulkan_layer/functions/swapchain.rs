use crate::vulkan_layer::dispatch;
use ash::vk;

pub unsafe extern "system" fn orbit_create_swapchain_khr(
    device: vk::Device,
    p_create_info: *const vk::SwapchainCreateInfoKHR,
    p_allocator: *const vk::AllocationCallbacks,
    p_swapchain: *mut vk::SwapchainKHR,
) -> vk::Result {
    let dev_map = unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let (_ash_dev, swapchain_dev) = &*dev_map.get(&device).expect("The device wasnt in the map");

    let result = unsafe {
        (swapchain_dev.fp().create_swapchain_khr)(device, p_create_info, p_allocator, p_swapchain)
    };
    if result != vk::Result::SUCCESS {
        return result;
    }
    let create_info =  unsafe { p_create_info.read() };
    // Create our own swapchains on top
    println!("{create_info:#?}");

    vk::Result::SUCCESS
}

const _: vk::PFN_vkCreateSwapchainKHR = orbit_create_swapchain_khr;

pub unsafe extern "system" fn orbit_destroy_swapchain_khr(
    device: vk::Device,
    p_swapchain: vk::SwapchainKHR,
    p_allocator: *const vk::AllocationCallbacks,
) {
    let dev_map = unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let Some(reference) = dev_map.get(&device) else {
        return;
    };
    let (_ash_dev, swapchain_dev) = &*reference;

    unsafe { (swapchain_dev.fp().destroy_swapchain_khr)(device, p_swapchain, p_allocator) };
}

const _: vk::PFN_vkDestroySwapchainKHR = orbit_destroy_swapchain_khr;
