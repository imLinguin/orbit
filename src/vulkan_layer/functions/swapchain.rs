use std::ffi::CStr;

use crate::vulkan_layer::{dispatch, shaders};
use ash::vk;

pub unsafe extern "system" fn orbit_create_swapchain_khr(
    device: vk::Device,
    p_create_info: *const vk::SwapchainCreateInfoKHR,
    p_allocator: *const vk::AllocationCallbacks,
    p_swapchain: *mut vk::SwapchainKHR,
) -> vk::Result {
    let dev_map = unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let data = &*dev_map.get(&device).expect("The device wasnt in the map");

    let result = unsafe {
        (data.ash_swapchain_device.fp().create_swapchain_khr)(
            device,
            p_create_info,
            p_allocator,
            p_swapchain,
        )
    };
    if result != vk::Result::SUCCESS {
        return result;
    }
    let create_info = unsafe { p_create_info.read() };
    // Create our own swapchains on top
    unsafe { create_pipeline(data, &create_info, p_allocator, p_swapchain) }
}

const _: vk::PFN_vkCreateSwapchainKHR = orbit_create_swapchain_khr;

pub unsafe extern "system" fn orbit_destroy_swapchain_khr(
    device: vk::Device,
    p_swapchain: vk::SwapchainKHR,
    p_allocator: *const vk::AllocationCallbacks,
) {
    let dev_map = unsafe { &*dispatch::ASH_DEVICE_MAP.load(std::sync::atomic::Ordering::Acquire) };
    let Some(reference) = dev_map.get(&device) else {
        return;
    };
    let data = &*reference;

    unsafe {
        (data.ash_swapchain_device.fp().destroy_swapchain_khr)(device, p_swapchain, p_allocator)
    };
}

const _: vk::PFN_vkDestroySwapchainKHR = orbit_destroy_swapchain_khr;

unsafe fn create_pipeline(
    data: &dispatch::DeviceStateData,
    create_info: &vk::SwapchainCreateInfoKHR,
    p_allocator: *const vk::AllocationCallbacks,
    p_swapchain: *mut vk::SwapchainKHR,
) -> vk::Result {
    let attachment_descriptions = [vk::AttachmentDescription::default()
        .format(create_info.image_format)
        .samples(vk::SampleCountFlags::TYPE_1)
        .load_op(vk::AttachmentLoadOp::LOAD)
        .store_op(vk::AttachmentStoreOp::STORE)
        .stencil_load_op(vk::AttachmentLoadOp::DONT_CARE)
        .stencil_store_op(vk::AttachmentStoreOp::DONT_CARE)
        .initial_layout(vk::ImageLayout::COLOR_ATTACHMENT_OPTIMAL)
        .final_layout(vk::ImageLayout::PRESENT_SRC_KHR)];
    let attachment_references = [vk::AttachmentReference::default()
        .attachment(0)
        .layout(vk::ImageLayout::COLOR_ATTACHMENT_OPTIMAL)];

    let subpasses = [vk::SubpassDescription::default()
        .pipeline_bind_point(vk::PipelineBindPoint::GRAPHICS)
        .color_attachments(&attachment_references)];
    let dependencies = [vk::SubpassDependency::default()
        .src_subpass(vk::SUBPASS_EXTERNAL)
        .dst_subpass(0)
        .src_stage_mask(vk::PipelineStageFlags::COLOR_ATTACHMENT_OUTPUT)
        .dst_stage_mask(vk::PipelineStageFlags::COLOR_ATTACHMENT_OUTPUT)
        .src_access_mask(vk::AccessFlags::empty())
        .dst_access_mask(vk::AccessFlags::COLOR_ATTACHMENT_WRITE)];
    let render_pass_info = vk::RenderPassCreateInfo::default()
        .subpasses(&subpasses)
        .dependencies(&dependencies)
        .attachments(&attachment_descriptions);

    let render_pass_result = unsafe {
        data.ash_device
            .create_render_pass(&render_pass_info, p_allocator.as_ref())
    };
    let render_pass = match render_pass_result {
        Ok(pass) => pass,
        Err(err) => return err,
    };

    // Shader Module x2
    let vert_shader_create_info =
        vk::ShaderModuleCreateInfo::default().code(shaders::get_shader(shaders::VERT_SPV));
    let vert_module_result = unsafe {
        data.ash_device
            .create_shader_module(&vert_shader_create_info, p_allocator.as_ref())
    };
    let vert_module = match vert_module_result {
        Ok(vert) => vert,
        Err(err) => return err,
    };

    let frag_shader_create_info =
        vk::ShaderModuleCreateInfo::default().code(shaders::get_shader(shaders::FRAG_SPV));
    let frag_module_result = unsafe {
        data.ash_device
            .create_shader_module(&frag_shader_create_info, p_allocator.as_ref())
    };
    let frag_module = match frag_module_result {
        Ok(frag) => frag,
        Err(err) => return err,
    };

    let sampler_create_info = vk::SamplerCreateInfo::default()
        .mag_filter(vk::Filter::LINEAR)
        .min_filter(vk::Filter::LINEAR)
        .mipmap_mode(vk::SamplerMipmapMode::LINEAR)
        .address_mode_u(vk::SamplerAddressMode::CLAMP_TO_EDGE)
        .address_mode_v(vk::SamplerAddressMode::CLAMP_TO_EDGE)
        .address_mode_w(vk::SamplerAddressMode::CLAMP_TO_EDGE)
        .max_lod(1.0);

    let sampler_result = unsafe {
        data.ash_device
            .create_sampler(&sampler_create_info, p_allocator.as_ref())
    };
    let sampler = match sampler_result {
        Ok(sampler) => sampler,
        Err(err) => return err,
    };
    // DescriptorPool
    let sampler_pool_size = vk::DescriptorPoolSize::default().descriptor_count(1);
    let descriptor_poll_create_info = vk::DescriptorPoolCreateInfo::default()
        .max_sets(1)
        .pool_sizes(&[sampler_pool_size]);

    // DescriptiorSetBinding
    let descriptor_set_binding_create_info = vk::DescriptorSetLayoutBinding::default()
        .descriptor_count(1)
        .descriptor_type(vk::DescriptorType::COMBINED_IMAGE_SAMPLER)
        .stage_flags(vk::ShaderStageFlags::FRAGMENT)
        .immutable_samplers(&[sampler]);

    // DescriptorSetLayout
    let descriptor_set_layout_create_info = vk::DescriptorSetLayoutCreateInfo::default();
    // PipelineCreateInfo
    let pipeline_layout_create_info = vk::PipelineLayoutCreateInfo::default();
    let pipeline_layout_result = unsafe {
        data.ash_device
            .create_pipeline_layout(&pipeline_layout_create_info, p_allocator.as_ref())
    };
    let pipeline_layout = match pipeline_layout_result {
        Ok(layout) => layout,
        Err(err) => return err,
    };

    // PipelineShaderStageCreate
    let shader_stage_name = unsafe { CStr::from_bytes_with_nul_unchecked(b"main\0") };
    let pipeline_shader_stage_create_infos = [
        vk::PipelineShaderStageCreateInfo::default()
            .stage(vk::ShaderStageFlags::VERTEX)
            .name(shader_stage_name)
            .module(vert_module),
        vk::PipelineShaderStageCreateInfo::default()
            .stage(vk::ShaderStageFlags::FRAGMENT)
            .name(shader_stage_name)
            .module(frag_module),
    ];
    // VkPipelineInputAssemptyState
    let pipeline_input_assembly_state_create_info =
        vk::PipelineInputAssemblyStateCreateInfo::default();
    // VkPipelineViewportState
    let pipeline_viewport_state_create_info = vk::PipelineViewportStateCreateInfo::default();
    // VkPipelineRasterizationState
    let pipeline_rasterization_state_create_info =
        vk::PipelineRasterizationStateCreateInfo::default();
    // VkPipelineMultisample
    let pipeline_multisample_state_create_info = vk::PipelineMultisampleStateCreateInfo::default();
    // VkPipelineColorBlendAttachment
    let pipeline_color_blend_attachments = [vk::PipelineColorBlendAttachmentState::default()];
    // VkPiplineDepthStencil
    let pipeline_depth_stencil_create_info = vk::PipelineDepthStencilStateCreateInfo::default();
    // VkPipelineColorBlendState
    let pipeline_color_blend_state = vk::PipelineColorBlendStateCreateInfo::default()
        .attachments(&pipeline_color_blend_attachments);
    // VkDynamicState
    let dynamic_states = [vk::DynamicState::VIEWPORT, vk::DynamicState::SCISSOR];
    let dynamic_state =
        vk::PipelineDynamicStateCreateInfo::default().dynamic_states(&dynamic_states);

    // GraphicsPipelineCreateInfo
    let pipeline_create_info = vk::GraphicsPipelineCreateInfo::default()
        .stages(&pipeline_shader_stage_create_infos)
        .input_assembly_state(&pipeline_input_assembly_state_create_info)
        .viewport_state(&pipeline_viewport_state_create_info)
        .rasterization_state(&pipeline_rasterization_state_create_info)
        .multisample_state(&pipeline_multisample_state_create_info)
        .depth_stencil_state(&pipeline_depth_stencil_create_info)
        .color_blend_state(&pipeline_color_blend_state)
        .dynamic_state(&dynamic_state)
        .layout(pipeline_layout)
        .render_pass(render_pass);

    let pipeline = unsafe {
        data.ash_device.create_graphics_pipelines(
            vk::PipelineCache::null(),
            &[pipeline_create_info],
            p_allocator.as_ref(),
        )
    };

    // Destroy Shader modules

    // Create our own image views and framebuffers
    let images_result = unsafe { data.ash_swapchain_device.get_swapchain_images(*p_swapchain) };
    let images = match images_result {
        Ok(images) => images,
        Err(err) => return err,
    };

    // Create command buffer pool
    let cmd_pool_create_info = vk::CommandPoolCreateInfo::default()
        .flags(vk::CommandPoolCreateFlags::RESET_COMMAND_BUFFER)
        .queue_family_index(data.graphics_queue.family_index);

    let command_pool_result = unsafe {
        data.ash_device
            .create_command_pool(&cmd_pool_create_info, p_allocator.as_ref())
    };

    match command_pool_result {
        Ok(command_pool) => {
            todo!("Command pool needs to be stored somewhere")
        }
        Err(e) => return e,
    }

    vk::Result::SUCCESS
}
