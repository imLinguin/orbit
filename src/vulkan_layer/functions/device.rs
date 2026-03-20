use std::{ffi::CStr, sync::atomic::Ordering};

use ash::vk;

use crate::vulkan_layer::{
    dispatch::{self, ASH_DEVICE_MAP, PHYSICAL_DEVICE_TO_INSTANCE},
    structs::{LayerDeviceCreateInfo, LayerFunction},
    utils::get_chain_info,
};

pub unsafe extern "system" fn orbit_create_device(
    gpu: vk::PhysicalDevice,
    p_create_info: *const vk::DeviceCreateInfo,
    p_allocator: *const vk::AllocationCallbacks,
    p_device: *mut vk::Device,
) -> vk::Result {
    let physical_to_instance_map = unsafe { &*PHYSICAL_DEVICE_TO_INSTANCE.load(Ordering::Acquire) };
    let instance = physical_to_instance_map
        .get(&gpu)
        .expect("Instance not in the physical device map");

    let base_struct: vk::BaseInStructure =
        unsafe { p_create_info.cast::<vk::BaseInStructure>().read() };
    let chain_info = unsafe {
        get_chain_info::<LayerDeviceCreateInfo>(&base_struct, LayerFunction::LAYER_LINK_INFO)
    };

    let Some(mut chain_info) = chain_info else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };
    let chain_info = unsafe { chain_info.as_mut() };
    let layer_info = unsafe { chain_info.u.p_layer_info.read() };

    let fp_get_instance_proc_addr = layer_info
        .pfn_next_get_instance_proc_addr
        .expect("No instance proc addr function");
    let fp_get_device_proc_addr = layer_info
        .pfn_next_get_device_proc_addr
        .expect("No device proc addr function");

    let f_name = unsafe { CStr::from_bytes_with_nul_unchecked(b"vkCreateDevice\0") };
    let fp_create_device: Option<vk::PFN_vkCreateDevice> =
        unsafe { std::mem::transmute(fp_get_instance_proc_addr(*instance, f_name.as_ptr())) };

    let Some(fp_create_device) = fp_create_device else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };

    chain_info.u.p_layer_info = layer_info.p_next;

    let result = unsafe { fp_create_device(gpu, p_create_info, p_allocator, p_device) };
    if result != vk::Result::SUCCESS {
        return result;
    }

    let _ = dispatch::GDPA.set(fp_get_device_proc_addr);

    let instance_map =
        unsafe { &*dispatch::ASH_INSTANCE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let ash_instance = instance_map
        .get(&*instance)
        .expect("No ash instance for Vulkan instance");

    let ash_device = unsafe { ash::Device::load(ash_instance.fp_v1_0(), *p_device) };
    let ash_swapchain_device = ash::khr::swapchain::Device::new(&ash_instance, &ash_device);
    let device_map =
        unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    device_map.insert(unsafe { *p_device }, (ash_device, ash_swapchain_device));

    vk::Result::SUCCESS
}

const _: vk::PFN_vkCreateDevice = orbit_create_device;

pub unsafe extern "system" fn orbit_destroy_device(
    device: vk::Device,
    p_allocator: *const vk::AllocationCallbacks,
) {
    let ash_devices = unsafe { &*ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let ash_device = ash_devices.remove(&device);

    let (dev, _swapchain_dev) = if let Some(dev) = ash_device {
        dev.1
    } else {
        return;
    };
    unsafe { (dev.fp_v1_0().destroy_device)(device, p_allocator) };
}

const _: vk::PFN_vkDestroyDevice = orbit_destroy_device;
