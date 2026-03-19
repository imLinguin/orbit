use ash::vk;
use std::ptr::NonNull;

use crate::vulkan_layer::structs::{LayerFunction, LayerInstanceCreateInfo};

pub unsafe fn get_instance_chain_info(
    structure: &vk::InstanceCreateInfo,
    function: LayerFunction,
) -> Option<NonNull<LayerInstanceCreateInfo>> {
    let mut ptr = structure.p_next.cast::<LayerInstanceCreateInfo>();
    while !ptr.is_null() {
        let chain_info = unsafe { ptr.read() };
        if chain_info.s_type == vk::StructureType::LOADER_INSTANCE_CREATE_INFO
            && chain_info.function == function
        {
            return Some(unsafe { NonNull::new_unchecked(ptr as _) });
        }
        ptr = chain_info.p_next.cast();
    }
    None
}
