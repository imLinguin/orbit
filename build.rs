use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

fn main() {
    // ── Paths ────────────────────────────────────────────────────────────────
    let manifest_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let shader_src = manifest_dir.join("shaders");
    let shader_out = PathBuf::from(std::env::var("OUT_DIR").unwrap()).join("shaders");
    let layer_out = manifest_dir.join("layer");

    fs::create_dir_all(&shader_out).expect("failed to create shader output dir");
    fs::create_dir_all(&layer_out).expect("failed to create layer output dir");

    // ── Shaders ──────────────────────────────────────────────────────────────
    compile_shader(&shader_src, &shader_out, "shader.vert", "vert.spv");
    compile_shader(&shader_src, &shader_out, "shader.frag", "frag.spv");

    // ── Vulkan implicit layer JSON ───────────────────────────────────────────
    write_layer_json(&layer_out, &manifest_dir);
    proto_compilation();

    println!("cargo:rerun-if-changed=build.rs");
}

// ── Shader compilation ───────────────────────────────────────────────────────

fn compile_shader(src_dir: &Path, out_dir: &Path, src_name: &str, out_name: &str) {
    println!("cargo:rerun-if-env-changed=GLSLC");
    println!("cargo:rerun-if-changed=shaders/shader.vert");
    println!("cargo:rerun-if-changed=shaders/shader.frag");

    let src_path = src_dir.join(src_name);
    let out_path = out_dir.join(out_name);

    // Locate glslc — prefer an explicit env override, fall back to PATH
    let glslc = std::env::var("GLSLC").unwrap_or_else(|_| "glslc".to_string());

    let status = Command::new(&glslc)
        .args([
            "-O",                     // optimise
            "--target-env=vulkan1.0", // Vulkan target — adjust if needed
            src_path.to_str().unwrap(),
            "-o",
            out_path.to_str().unwrap(),
        ])
        .status()
        .unwrap_or_else(|e| panic!("failed to run glslc (`{glslc}`): {e}"));

    if !status.success() {
        panic!("glslc failed for {src_name} (exit code: {status})");
    }
}

// ── Shader compilation ───────────────────────────────────────────────────────
fn proto_compilation() {
    println!("cargo:rerun-if-changed=proto/heroic.overlay.common.proto");
    println!("cargo:rerun-if-changed=proto/heroic.overlay.content.proto");
    println!("cargo:rerun-if-changed=proto/heroic.overlay.render.proto");

    prost_build::compile_protos(
        &[
            "proto/heroic.overlay.common.proto",
            "proto/heroic.overlay.content.proto",
            "proto/heroic.overlay.render.proto",
        ],
        &["proto"],
    )
    .expect("Failed to compile protocols");
}

// ── Vulkan implicit layer JSON ───────────────────────────────────────────────

fn write_layer_json(layer_dir: &Path, manifest_dir: &Path) {
    // The shared-library path can be overridden via an env var at build time.
    // Default assumes the .so / .dll lives next to the manifest (adjust as needed).
    let lib_path = std::env::var("LAYER_LIB_PATH").unwrap_or_else(|_| {
        // Produce a sensible default per platform
        let lib_name = if cfg!(target_os = "windows") {
            "orbit.dll"
        } else if cfg!(target_os = "macos") {
            "liborbit.dylib"
        } else {
            "liborbit.so"
        };
        manifest_dir
            .join("target")
            .join("debug")
            .join(lib_name)
            .to_string_lossy()
            .into_owned()
    });

    let layer_json = serde_json::json!({
        "file_format_version": "1.2.1",
        "layer": {
            "name": "VK_LAYER_HEROIC_orbit",
            "type": "GLOBAL",
            "api_version": "1.3.0",
            "library_path": lib_path,
            "description": "GOG Galaxy Overlay renderer for Linux",
            "implementation_version": "1",
            "functions": {
                "vkNegotiateLoaderLayerInterfaceVersion": "orbit_negotiate_loader_layer_interface_version",
                "vkGetInstanceProcAddr": "orbit_get_instance_proc_addr",
                "vkGetDeviceProcAddr": "orbit_get_device_proc_addr"
            },
            "enable_environment": {
                "HEROIC_GALAXY_OVERLAY": "1"
            },
            "disable_environment": {
                "DISABLE_HEROIC_GALAXY_OVERLAY": "1"
            }
        }
    }
    );

    let json_path = layer_dir.join("VK_LAYER_HEROIC_orbit.json");
    let pretty = serde_json::to_string_pretty(&layer_json).expect("failed to serialise layer JSON");
    fs::write(&json_path, pretty).expect("failed to write layer JSON");
}
