use std::ffi::CStr;

use crate::vulkan_layer::{dispatch, orbit_get_instance_proc_addr};
use crate::vulkan_layer::structs::LayerFunction;
use crate::vulkan_layer::utils::get_instance_chain_info;
use ash::vk;

pub unsafe extern "system" fn orbit_create_instance(
    p_create_info: *const vk::InstanceCreateInfo,
    p_allocator: *const vk::AllocationCallbacks,
    p_instance: *mut vk::Instance,
) -> vk::Result {
    let create_info = unsafe { p_create_info.read() };
    let chain_info =
        unsafe { get_instance_chain_info(&create_info, LayerFunction::LAYER_LINK_INFO) };
    let Some(mut chain_info) = chain_info else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };

    let chain_info = unsafe { chain_info.as_mut() };
    assert!(!(unsafe { chain_info.u.p_layer_info }.is_null()));
    let layer_info = unsafe { chain_info.u.p_layer_info.read() };
    let fp_get_instance_proc_addr: vk::PFN_vkGetInstanceProcAddr = layer_info
        .pfn_next_get_instance_proc_addr
        .expect("layer info without instance proc addr");

    let name = unsafe { CStr::from_bytes_with_nul_unchecked(b"vkCreateInstance\0") };
    let vk_create_instance: vk::PFN_vkCreateInstance = unsafe {
        std::mem::transmute(fp_get_instance_proc_addr(
            vk::Instance::null(),
            name.as_ptr(),
        ))
    };

    chain_info.u.p_layer_info = layer_info.p_next;

    let vk_create_instance: vk::PFN_vkCreateInstance =
        unsafe { std::mem::transmute(vk_create_instance) };

    let result: vk::Result = unsafe { vk_create_instance(p_create_info, p_allocator, p_instance) };
    if result != vk::Result::SUCCESS {
        return result;
    }

    // INIT DISPATCH TABLE
    let entry = unsafe {
        ash::Entry::from_static_fn(ash::StaticFn {
            get_instance_proc_addr: orbit_get_instance_proc_addr,
        })
    };

    let _ = dispatch::INSTANCE_ENTRY.set(entry);
    let _ = dispatch::GIPA.set(fp_get_instance_proc_addr);
    
    vk::Result::SUCCESS
}
const _: vk::PFN_vkCreateInstance = orbit_create_instance;
