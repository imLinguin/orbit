use ash::vk;
use dashmap::DashMap;
use std::{
    ptr,
    sync::{OnceLock, atomic::AtomicPtr},
};

pub static INSTANCE_ENTRY: OnceLock<ash::Entry> = OnceLock::new();
pub static GIPA: OnceLock<vk::PFN_vkGetInstanceProcAddr> = OnceLock::new();
pub static GDPA: OnceLock<vk::PFN_vkGetDeviceProcAddr> = OnceLock::new();

pub static ASH_INSTANCE_MAP: AtomicPtr<DashMap<vk::Instance, InstanceData>> =
    AtomicPtr::new(ptr::null_mut());
pub static ASH_DEVICE_MAP: AtomicPtr<DashMap<vk::Device, DeviceStateData>> =
    AtomicPtr::new(ptr::null_mut());
pub static QUEUE_DATA_MAP: AtomicPtr<DashMap<vk::Queue, QueueData>> =
    AtomicPtr::new(ptr::null_mut());
pub static PHYSICAL_DEVICE_TO_INSTANCE: AtomicPtr<DashMap<vk::PhysicalDevice, vk::Instance>> =
    AtomicPtr::new(ptr::null_mut());

pub struct InstanceData {
    pub ash_instance: ash::Instance,
    pub surface_instance: ash::khr::surface::Instance,
    pub ash_wayland_surface: ash::khr::wayland_surface::Instance,
}

#[derive(Clone)]
pub struct QueueData {
    pub device: vk::Device,
    pub queue: vk::Queue,
    pub family_index: u32,
    pub queue_flags: vk::QueueFlags,
}

pub struct DeviceStateData {
    pub ash_device: ash::Device,
    pub ash_swapchain_device: ash::khr::swapchain::Device,
    pub graphics_queue: QueueData,
    pub queues: Vec<QueueData>,
}
