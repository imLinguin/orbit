use ash::vk::{self, PFN_vkVoidFunction};
use std::ffi::{CStr, c_char};
use std::ptr;

mod dispatch;
mod functions;
mod structs;
mod utils;
use structs::{NegotiateLayerInterface, NegotiateLayerStructType};

#[unsafe(no_mangle)]
unsafe extern "system" fn orbit_NegotiateLoaderLayerInterfaceVersion(
    version_struct: *mut NegotiateLayerInterface,
) -> vk::Result {
    let version = unsafe { version_struct.as_mut() }.unwrap();

    version.s_type = NegotiateLayerStructType::INTERFACE_STRUCT;
    version.p_next = ptr::null_mut();
    version.loader_layer_interface_version = 2;
    version.vk_get_instance_proc_addr = Some(orbit_get_instance_proc_addr);
    version.vk_get_device_proc_addr = None;
    version.vk_get_physical_device_proc_addr = None;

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
            b"vkCreateInstance" => functions::orbit_create_instance as _,
            _ => break,
        };
        return unsafe { std::mem::transmute(pfn) };
    }

    let gipa = dispatch::GIPA.get()?;

    unsafe { gipa(instance, p_name) }
}
const _: vk::PFN_vkGetInstanceProcAddr = orbit_get_instance_proc_addr;