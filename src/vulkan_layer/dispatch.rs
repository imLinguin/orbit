use std::sync::OnceLock;
use ash::vk;

pub static INSTANCE_ENTRY: OnceLock<ash::Entry> = OnceLock::new();
pub static GIPA: OnceLock<vk::PFN_vkGetInstanceProcAddr> = OnceLock::new();
pub static GDPA: OnceLock<vk::PFN_vkGetDeviceProcAddr> = OnceLock::new();