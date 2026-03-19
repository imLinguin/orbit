use ash::vk;

pub unsafe extern "system" fn orbit_create_device(
    gpu: vk::PhysicalDevice,
    p_create_info: *const vk::DeviceCreateInfo,
    p_allocator: *const vk::AllocationCallbacks,
    p_device: *mut vk::Device
) -> vk::Result {



    vk::Result::SUCCESS
}

const _: vk::PFN_vkCreateDevice = orbit_create_device;
