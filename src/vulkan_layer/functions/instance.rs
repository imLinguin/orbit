use std::ffi::CStr;

use crate::vulkan_layer::dispatch;
use crate::vulkan_layer::structs::{LayerFunction, LayerInstanceCreateInfo};
use crate::vulkan_layer::utils::get_chain_info;
use ash::vk;

pub unsafe extern "system" fn orbit_create_instance(
    p_create_info: *const vk::InstanceCreateInfo,
    p_allocator: *const vk::AllocationCallbacks,
    p_instance: *mut vk::Instance,
) -> vk::Result {
    let base_struct: vk::BaseInStructure =
        unsafe { p_create_info.cast::<vk::BaseInStructure>().read() };
    let chain_info = unsafe {
        get_chain_info::<LayerInstanceCreateInfo>(&base_struct, LayerFunction::LAYER_LINK_INFO)
    };
    let Some(mut chain_info) = chain_info else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };

    let chain_info = unsafe { chain_info.as_mut() };

    let layer_info = unsafe { chain_info.u.p_layer_info.read() };
    let fp_get_instance_proc_addr: vk::PFN_vkGetInstanceProcAddr = layer_info
        .pfn_next_get_instance_proc_addr
        .expect("layer info without instance proc addr");

    let name = unsafe { CStr::from_bytes_with_nul_unchecked(b"vkCreateInstance\0") };
    let vk_create_instance: Option<vk::PFN_vkCreateInstance> = unsafe {
        std::mem::transmute(fp_get_instance_proc_addr(
            vk::Instance::null(),
            name.as_ptr(),
        ))
    };

    let Some(vk_create_instance) = vk_create_instance else {
        return vk::Result::ERROR_INITIALIZATION_FAILED;
    };

    chain_info.u.p_layer_info = layer_info.p_next;
    let result: vk::Result = unsafe { vk_create_instance(p_create_info, p_allocator, p_instance) };
    if result != vk::Result::SUCCESS {
        return result;
    }

    // INIT DISPATCH TABLE
    // This causes issues with MESA's device_select layer since I believe
    // querying global functions on layers ProcAddr implementation is UB
    let entry = unsafe {
        ash::Entry::from_static_fn(ash::StaticFn {
            get_instance_proc_addr: fp_get_instance_proc_addr,
        })
    };
    let _ = dispatch::INSTANCE_ENTRY.set(entry.clone());
    let _ = dispatch::GIPA.set(fp_get_instance_proc_addr);

    // Init ash dispatch wrapper
    let ash_instance = unsafe { ash::Instance::load(entry.static_fn(), *p_instance) };
    let ash_khr_surface = ash::khr::surface::Instance::new(&entry, &ash_instance);
    let ash_wayland_surface = ash::khr::wayland_surface::Instance::new(&entry, &ash_instance);
    // Store physical devices mapping
    let physical_map = dashmap::DashMap::new();
    let physical_devices = unsafe { ash_instance.enumerate_physical_devices() }.unwrap();
    for device in physical_devices {
        physical_map.insert(device, unsafe { *p_instance });
    }

    if dispatch::ASH_INSTANCE_MAP
        .load(std::sync::atomic::Ordering::Acquire)
        .is_null()
    {
        let instance_map = dashmap::DashMap::new();
        dispatch::ASH_INSTANCE_MAP.store(
            Box::into_raw(Box::new(instance_map)),
            std::sync::atomic::Ordering::Release,
        )
    }

    if dispatch::ASH_DEVICE_MAP
        .load(std::sync::atomic::Ordering::Acquire)
        .is_null()
    {
        dispatch::ASH_DEVICE_MAP.store(
            Box::into_raw(Box::new(dashmap::DashMap::new())),
            std::sync::atomic::Ordering::Release,
        );
    }

    if dispatch::QUEUE_DATA_MAP
        .load(std::sync::atomic::Ordering::Acquire)
        .is_null()
    {
        dispatch::QUEUE_DATA_MAP.store(
            Box::into_raw(Box::new(dashmap::DashMap::new())),
            std::sync::atomic::Ordering::Release,
        );
    }

    let instance_map =
        unsafe { &*dispatch::ASH_INSTANCE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    instance_map.insert(
        unsafe { *p_instance },
        dispatch::InstanceData {
            ash_instance,
            surface_instance: ash_khr_surface,
            ash_wayland_surface,
        },
    );

    dispatch::PHYSICAL_DEVICE_TO_INSTANCE.store(
        Box::into_raw(Box::new(physical_map)),
        std::sync::atomic::Ordering::Release,
    );

    vk::Result::SUCCESS
}
const _: vk::PFN_vkCreateInstance = orbit_create_instance;
