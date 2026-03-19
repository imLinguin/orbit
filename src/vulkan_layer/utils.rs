use ash::vk;
use std::ptr::NonNull;

use crate::vulkan_layer::structs::{LayerCreateInfo, LayerFunction};

pub unsafe fn get_chain_info<T>(
    structure: &vk::BaseInStructure,
    function: LayerFunction,
) -> Option<NonNull<T>>
where
    T: LayerCreateInfo,
{
    let mut ptr = structure.p_next.cast::<T>();
    while !ptr.is_null() {
        let chain_info = unsafe { ptr.read() };
        if chain_info.s_type() == T::STRUCTURE_TYPE
            && chain_info.function() == function
        {
            return Some(unsafe { NonNull::new_unchecked(ptr as _) });
        }
        ptr = chain_info.p_next().cast();
    }
    None
}
