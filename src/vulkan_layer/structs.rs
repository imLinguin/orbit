#![allow(non_camel_case_types)]

use ash::vk;
use std::os::raw::c_void;

type PFN_vkSetInstanceLoaderData =
    unsafe extern "system" fn(instance: vk::Instance, object: *const c_void) -> vk::Result;
type PFN_vkSetDeviceLoaderData =
    unsafe extern "system" fn(device: vk::Device, object: *const c_void) -> vk::Result;
type PFN_vkLayerCreateDevice = unsafe extern "system" fn(
    instance: vk::Instance,
    physical_device: vk::PhysicalDevice,
    p_create_info: *const vk::DeviceCreateInfo,
    p_allocator: *const vk::AllocationCallbacks,
    p_device: *mut vk::Device,
    layer_gipa: vk::PFN_vkGetInstanceProcAddr,
    nex_gdpa: *mut vk::PFN_vkGetDeviceProcAddr,
) -> vk::Result;

type PFN_vkLayerDestroyDevice = unsafe extern "system" fn(
    physical_device: vk::Device,
    p_allocator: *const vk::AllocationCallbacks,
    destroy_function: vk::PFN_vkDestroyDevice,
) -> vk::Result;

#[repr(transparent)]
pub struct NegotiateLayerStructType(pub i32);
#[allow(dead_code)]
impl NegotiateLayerStructType {
    pub const UNINITIALIZED: Self = Self(0);
    pub const INTERFACE_STRUCT: Self = Self(1);
}

#[repr(C)]
pub struct NegotiateLayerInterface {
    pub s_type: NegotiateLayerStructType,
    pub p_next: *mut c_void,
    pub loader_layer_interface_version: u32,
    pub vk_get_instance_proc_addr: Option<vk::PFN_vkGetInstanceProcAddr>,
    pub vk_get_device_proc_addr: Option<vk::PFN_vkGetDeviceProcAddr>,
    pub vk_get_physical_device_proc_addr: Option<vk::PFN_vkGetDeviceProcAddr>,
}

#[repr(transparent)]
#[derive(PartialEq, Eq, Clone, Copy)]
pub struct LayerFunction(pub i32);
#[allow(dead_code)]
impl LayerFunction {
    pub const LAYER_LINK_INFO: Self = Self(0);
    pub const LOADER_DATA_CALLBACK: Self = Self(1);
    pub const LAYER_CREATE_DEVICE_CALLBACK: Self = Self(2);
    pub const LOADER_FEATURES: Self = Self(3);
}

#[repr(transparent)]
#[derive(Clone, Copy)]
pub struct LoaderFeatureFlags(pub i32);
#[allow(dead_code)]
impl LoaderFeatureFlags {
    pub const FEATURE_PHYSICAL_DEVICE_SORTING: Self = Self(0x00000001);
}

#[repr(C)]
pub struct LayerInstanceLink {
    pub p_next: *const LayerInstanceLink,
    pub pfn_next_get_instance_proc_addr: Option<vk::PFN_vkGetInstanceProcAddr>,
    pub pfn_next_get_physical_device_proc_addr: Option<vk::PFN_vkGetDeviceProcAddr>,
}

#[repr(C)]
pub struct LayerDeviceLink {
    pub p_next: *const LayerDeviceLink,
    pub pfn_next_get_instance_proc_addr: Option<vk::PFN_vkGetInstanceProcAddr>,
    pub pfn_next_get_device_proc_addr: Option<vk::PFN_vkGetDeviceProcAddr>,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct LayerDeviceFunctions {
    pub pfn_layer_create_device: PFN_vkLayerCreateDevice,
    pub pfn_layer_destroy_device: PFN_vkLayerDestroyDevice,
}

#[repr(C)]
pub union LayerInstanceCreateInfoU {
    pub p_layer_info: *const LayerInstanceLink,
    pub pfn_set_instance_loader_data: PFN_vkSetInstanceLoaderData,
    pub layer_device: LayerDeviceFunctions,
    pub loader_features: LoaderFeatureFlags,
}

#[repr(C)]
pub struct LayerInstanceCreateInfo {
    pub s_type: vk::StructureType,
    pub p_next: *const c_void,
    pub function: LayerFunction,
    pub u: LayerInstanceCreateInfoU,
}

#[repr(C)]
pub union LayerDeviceCreateInfoU {
    pub p_layer_info: *const LayerDeviceLink,
    pub pfn_set_device_loader_data: PFN_vkSetDeviceLoaderData,
}

#[repr(C)]
pub struct LayerDeviceCreateInfo {
    pub s_type: vk::StructureType,
    pub p_next: *const c_void,
    pub function: LayerFunction,
    pub u: LayerDeviceCreateInfoU,
}

pub trait LayerCreateInfo {
    const STRUCTURE_TYPE: vk::StructureType;
    fn s_type(&self) -> vk::StructureType;
    fn p_next(&self) -> *const c_void;
    fn function(&self) -> LayerFunction;
}

impl LayerCreateInfo for LayerDeviceCreateInfo {
    const STRUCTURE_TYPE: vk::StructureType = vk::StructureType::LOADER_DEVICE_CREATE_INFO;

    fn s_type(&self) -> vk::StructureType {
        self.s_type
    }

    fn p_next(&self) -> *const c_void {
        self.p_next
    }

    fn function(&self) -> LayerFunction {
        self.function
    }
}

impl LayerCreateInfo for LayerInstanceCreateInfo {
    const STRUCTURE_TYPE: vk::StructureType = vk::StructureType::LOADER_INSTANCE_CREATE_INFO;

    fn s_type(&self) -> vk::StructureType {
        self.s_type
    }

    fn p_next(&self) -> *const c_void {
        self.p_next
    }

    fn function(&self) -> LayerFunction {
        self.function
    }
}
