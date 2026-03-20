use crate::vulkan_layer::dispatch;
use ash::vk;

pub unsafe extern "system" fn orbit_create_wayland_surface(
    instance: vk::Instance,
    p_create_info: *const vk::WaylandSurfaceCreateInfoKHR,
    p_allocator: *const vk::AllocationCallbacks,
    p_surface: *mut vk::SurfaceKHR,
) -> vk::Result {
    let instance_map =
        unsafe { &*dispatch::ASH_INSTANCE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let orbit_instance = instance_map.get(&instance).expect("Unknown instance");

    // TODO: Hook into wayland to track key presses

    unsafe {
        (orbit_instance
            .ash_wayland_surface
            .fp()
            .create_wayland_surface_khr)(instance, p_create_info, p_allocator, p_surface)
    }
}

const _: vk::PFN_vkCreateWaylandSurfaceKHR = orbit_create_wayland_surface;
