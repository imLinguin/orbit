use std::{
    ffi::{CStr, c_void},
    sync::atomic::Ordering,
};

use ash::vk::{self, Handle};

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
    let load_data_info = unsafe {
        get_chain_info::<LayerDeviceCreateInfo>(&base_struct, LayerFunction::LOADER_DATA_CALLBACK)
    };

    let Some(mut chain_info) = chain_info else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };
    let Some(mut load_data_info) = load_data_info else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };
    let chain_info = unsafe { chain_info.as_mut() };
    let load_data_info = unsafe { load_data_info.as_mut() };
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
    let instance_data = instance_map
        .get(&*instance)
        .expect("No ash instance for Vulkan instance");

    let ash_device = unsafe { ash::Device::load(instance_data.ash_instance.fp_v1_0(), *p_device) };
    let ash_swapchain_device =
        ash::khr::swapchain::Device::new(&instance_data.ash_instance, &ash_device);

    let createinfo = unsafe { p_create_info.read() };
    let properties = unsafe {
        instance_data
            .ash_instance
            .get_physical_device_queue_family_properties(gpu)
    };

    let queue_create_infos = unsafe {
        std::slice::from_raw_parts(
            createinfo.p_queue_create_infos,
            createinfo.queue_create_info_count as usize,
        )
    };

    let mut queues = Vec::new();
    let mut graphics_queue = std::mem::MaybeUninit::zeroed();
    let queue_map =
        unsafe { &*dispatch::QUEUE_DATA_MAP.load(std::sync::atomic::Ordering::Acquire) };
    for queue_create_info in queue_create_infos {
        for i in 0..queue_create_info.queue_count {
            let queue = unsafe {
                ash_device.get_device_queue(queue_create_info.queue_family_index, i as u32)
            };

            let _ = unsafe {
                (load_data_info.u.pfn_set_device_loader_data)(
                    *p_device,
                    queue.as_raw() as usize as *const c_void,
                )
            };

            let data = dispatch::QueueData {
                device: unsafe { *p_device },
                queue,
                family_index: queue_create_info.queue_family_index,
                queue_flags: properties
                    .get(queue_create_info.queue_family_index as usize)
                    .unwrap()
                    .queue_flags,
            };
            if data.queue_flags.contains(vk::QueueFlags::GRAPHICS) {
                graphics_queue.write(data.clone());
            }

            queue_map.insert(queue, data.clone());
            queues.push(data.clone());
        }
    }

    let device_map =
        unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    device_map.insert(
        unsafe { *p_device },
        dispatch::DeviceStateData {
            ash_device,
            ash_swapchain_device,
            graphics_queue: unsafe { graphics_queue.assume_init() },
            queues,
        },
    );

    vk::Result::SUCCESS
}

const _: vk::PFN_vkCreateDevice = orbit_create_device;

pub unsafe extern "system" fn orbit_destroy_device(
    device: vk::Device,
    p_allocator: *const vk::AllocationCallbacks,
) {
    let ash_devices = unsafe { &*ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let ash_device = ash_devices.remove(&device);

    let data = if let Some(dev) = ash_device {
        dev.1
    } else {
        return;
    };
    unsafe { (data.ash_device.fp_v1_0().destroy_device)(device, p_allocator) };
}

const _: vk::PFN_vkDestroyDevice = orbit_destroy_device;
