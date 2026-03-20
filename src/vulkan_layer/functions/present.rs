use crate::vulkan_layer::dispatch;
use ash::vk;

pub unsafe extern "system" fn orbit_queue_present_khr(
    queue: vk::Queue,
    present_info: *const vk::PresentInfoKHR,
) -> vk::Result {
    let queue_map =
        unsafe { &*dispatch::QUEUE_DATA_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let device_map =
        unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let queue_data = queue_map.get(&queue).expect("Queue not in the map");
    let device_data = device_map.get(&queue_data.device).expect("No device data");

    unsafe { (device_data.ash_swapchain_device.fp().queue_present_khr)(queue, present_info) }
}

const _: vk::PFN_vkQueuePresentKHR = orbit_queue_present_khr;
