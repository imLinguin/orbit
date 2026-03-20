use ash::vk::{self, PFN_vkVoidFunction};
use std::ffi::{CStr, c_char};

mod dispatch;
mod functions;
mod shaders;
mod structs;
mod utils;
use structs::NegotiateLayerInterface;

#[unsafe(no_mangle)]
unsafe extern "system" fn orbit_negotiate_loader_layer_interface_version(
    version_struct: *mut NegotiateLayerInterface,
) -> vk::Result {
    let version = unsafe { version_struct.as_mut() }.unwrap();

    version.loader_layer_interface_version = 2;
    version.vk_get_instance_proc_addr = Some(orbit_get_instance_proc_addr);
    version.vk_get_device_proc_addr = Some(orbit_get_device_proc_addr);

    vk::Result::SUCCESS
}

#[unsafe(no_mangle)]
unsafe extern "system" fn orbit_get_instance_proc_addr(
    instance: vk::Instance,
    p_name: *const c_char,
) -> PFN_vkVoidFunction {
    let name = unsafe { CStr::from_ptr(p_name) };
    loop {
        let pfn: *const () = match name.to_bytes() {
            b"vkGetInstanceProcAddr" => orbit_get_instance_proc_addr as _,
            b"vkGetDeviceProcAddr" => orbit_get_device_proc_addr as _,
            b"vkCreateInstance" => functions::orbit_create_instance as _,
            b"vkCreateDevice" => functions::orbit_create_device as _,
            b"vkDestroyDevice" => functions::orbit_destroy_device as _,
            #[cfg(feature = "wayland")]
            b"vkCreateWaylandSurfaceKHR" => functions::orbit_create_wayland_surface as _,
            _ => break,
        };
        return unsafe { std::mem::transmute(pfn) };
    }

    let gipa = dispatch::GIPA.get()?;

    unsafe { gipa(instance, p_name) }
}
const _: vk::PFN_vkGetInstanceProcAddr = orbit_get_instance_proc_addr;

unsafe extern "system" fn orbit_get_device_proc_addr(
    device: vk::Device,
    p_name: *const c_char,
) -> PFN_vkVoidFunction {
    let name = unsafe { CStr::from_ptr(p_name) };
    loop {
        let pfn: *const () = match name.to_bytes() {
            b"vkGetDeviceProcAddr" => orbit_get_device_proc_addr as _,
            b"vkCreateDevice" => functions::orbit_create_device as _,
            b"vkDestroyDevice" => functions::orbit_destroy_device as _,
            b"vkCreateSwapchainKHR" => functions::orbit_create_swapchain_khr as _,
            b"vkDestroySwapchainKHR" => functions::orbit_destroy_swapchain_khr as _,
            b"vkQueuePresentKHR" => functions::orbit_queue_present_khr as _,
            _ => break,
        };
        return unsafe { std::mem::transmute(pfn) };
    }

    let gdpa = dispatch::GDPA.get()?;
    unsafe { gdpa(device, p_name) }
}

const _: vk::PFN_vkGetDeviceProcAddr = orbit_get_device_proc_addr;
