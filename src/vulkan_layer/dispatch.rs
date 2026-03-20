use ash::vk;
use dashmap::DashMap;
use std::{
    ptr,
    sync::{OnceLock, atomic::AtomicPtr},
};

pub static INSTANCE_ENTRY: OnceLock<ash::Entry> = OnceLock::new();
pub static GIPA: OnceLock<vk::PFN_vkGetInstanceProcAddr> = OnceLock::new();
pub static GDPA: OnceLock<vk::PFN_vkGetDeviceProcAddr> = OnceLock::new();

pub static ASH_INSTANCE_MAP: AtomicPtr<DashMap<vk::Instance, ash::Instance>> = AtomicPtr::new(ptr::null_mut());
pub static ASH_DEVICE_MAP: AtomicPtr<DashMap<vk::Device, (ash::Device, ash::khr::swapchain::Device)>> = AtomicPtr::new(ptr::null_mut());
pub static PHYSICAL_DEVICE_TO_INSTANCE: AtomicPtr<DashMap<vk::PhysicalDevice, vk::Instance>> = AtomicPtr::new(ptr::null_mut());
