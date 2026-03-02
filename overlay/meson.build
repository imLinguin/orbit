static_lib_sources = files('vulkan.cpp', 'overlay.cpp')

orbit_static = static_library(
  'orbit',
  static_lib_sources,
  install : true,
  gnu_symbol_visibility : 'hidden',
)

orbit_shared_vk = shared_library(
    'orbit',
    link_with: orbit_static,
    install: true
)


orbit_shared_opengl = shared_library(
    'orbit_opengl',
    link_with: orbit_static,
    install: true
)