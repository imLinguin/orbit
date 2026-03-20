pub const VERT_SPV: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/shaders/vert.spv"));
pub const FRAG_SPV: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/shaders/frag.spv"));

pub const fn get_shader(shader: &[u8]) -> &'static [u32] {
    unsafe { std::slice::from_raw_parts(shader.as_ptr() as *const u32, shader.len() / 4) }
}
